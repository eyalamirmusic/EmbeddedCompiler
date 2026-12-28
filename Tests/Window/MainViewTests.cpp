#include "Keys.h"

#include <EmbeddedCompiler/Window/MainView.h>

#include <eacp/Core/App/App.h>
#include <eacp/Core/Plugins/DynamicLibrary.h>
#include <eacp/Core/Process/Process.h>
#include <eacp/Core/Threads/EventLoop.h>

#include <NanoTest/NanoTest.h>

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <filesystem>

using namespace nano;
using namespace eacp;
using namespace EmbeddedCompiler;

namespace KeyCode = eacp::Graphics::KeyCode;

namespace
{
constexpr auto enoughForAnyBuild = Time::MS {60'000};
constexpr auto succeeded = std::string_view {"Succeeded: "};

const auto needsNoDisplayOrHardwareGPU = []
{
    Apps::setHeadless(true);
    setEnv("EACP_VK_SOFTWARE", "1");
    return true;
}();

struct Folders
{
    Folders()
    {
        Files::createDirectories(builds);
        check(::mkfifo(pipe.c_str(), S_IRUSR | S_IWUSR) == 0);
    }

    BuildSettings settings() const
    {
        auto result = BuildSettings {};
        result.compiler = EMBEDDED_COMPILER_APP;
        result.temporaryDirectory = builds;
        return result;
    }

    bool hasNoBuilds() const { return std::filesystem::is_empty(builds.str()); }

    // Its compilation says "started" and then waits for the pipe forever.
    std::string endlessSource() const
    {
        return "#warning started\n#include \"" + pipe.str() + "\"\n";
    }

    // Lets the compiler go on when it is still there.
    bool isEndlessSourceBeingCompiled() const
    {
        const auto writer = ::open(pipe.c_str(), O_WRONLY | O_NONBLOCK);

        if (writer < 0)
            return false;

        ::close(writer);
        return true;
    }

    TemporaryFile root;
    FilePath builds = root.path() / "builds";
    FilePath pipe = root.path() / "pipe.h";
};

std::string getStatus(const MainView& view)
{
    return view.toolbar.root.status.getText();
}

bool waitForTheEnd(const MainView& view)
{
    return Threads::runEventLoopUntil([&] { return !view.isBuilding(); },
                                      enoughForAnyBuild);
}

bool hasStarted(const MainView& view)
{
    return view.log.text().find("started") != std::string::npos;
}

bool startEndless(MainView& view, const Folders& folders)
{
    view.source.setText(folders.endlessSource());
    view.build();

    return Threads::runEventLoopUntil([&] { return hasStarted(view); },
                                      enoughForAnyBuild);
}

struct ClosedWhileBuilding
{
    ClosedWhileBuilding(const Graphics::WindowOptions& options,
                        const Folders* folders)
        : content(options, folders->settings())
    {
        content.view.log.onTextChanged = [this]
        {
            if (hasStarted(content.view))
                Threads::callAsync([] { Apps::quit(); });
        };

        content.view.source.setText(folders->endlessSource());
        content.view.build();
    }

    Graphics::ViewWindow<MainView> content;
};
} // namespace

auto tSample = test("Window/shortcutBuildsTheSampleAsALibrary") = []
{
    auto folders = Folders {};
    auto view = MainView {folders.settings()};

    check(view.source.hasFocus());
    check(view.dispatchKeyEvent(Keys::shortcut(KeyCode::B)));
    check(view.isBuilding());
    check(getStatus(view) == "Building...");
    check(!view.toolbar.root.build.isEnabled());
    check(view.toolbar.root.cancel.isEnabled());

    check(waitForTheEnd(view));

    const auto status = getStatus(view);
    check(status.starts_with(succeeded));
    check(view.log.text().empty());
    check(view.toolbar.root.build.isEnabled());
    check(!view.toolbar.root.cancel.isEnabled());

    auto library = Plugins::DynamicLibrary {status.substr(succeeded.size())};
    auto answer = library.findFunction<int (*)()>("answer");
    check(answer != nullptr && answer() == 42);
};

auto tExecutable = test("Window/buttonBuildsTheSampleAsAnExecutable") = []
{
    auto folders = Folders {};
    auto view = MainView {folders.settings()};

    view.toolbar.root.executable.setChecked(true);
    view.toolbar.root.build.button.onClick();
    check(waitForTheEnd(view));

    const auto status = getStatus(view);
    check(status.starts_with(succeeded));

    const auto program = Processes::run(status.substr(succeeded.size()));
    check(program.exitCode == 0);
    check(program.output == "The answer is 42\n");
};

auto tFailure = test("Window/logShowsOnlyTheLatestBuild") = []
{
    auto folders = Folders {};
    auto view = MainView {folders.settings()};

    view.source.setText("int first = missing;\n");
    view.build();
    check(waitForTheEnd(view));

    check(getStatus(view) == "Failed (exit code 1)");
    check(view.log.text().starts_with("main.cpp:1:"));

    view.source.setText("int first = 1;\n");
    view.build();
    check(view.log.text().empty());
    check(waitForTheEnd(view));

    check(getStatus(view).starts_with(succeeded));
    check(view.log.text().empty());
};

auto tCancel = test("Window/cancelEndsTheBuild") = []
{
    auto folders = Folders {};
    auto view = MainView {folders.settings()};
    check(startEndless(view, folders));

    view.toolbar.root.cancel.button.onClick();
    check(waitForTheEnd(view));

    check(getStatus(view) == "Cancelled");
    check(!folders.isEndlessSourceBeingCompiled());
};

auto tMissing = test("Window/missingCompilerIsNamed") = []
{
    auto folders = Folders {};
    auto settings = folders.settings();
    settings.compiler = "/absent/compiler";
    auto view = MainView {settings};

    view.build();
    check(waitForTheEnd(view));

    check(getStatus(view) == "Could not start /absent/compiler");
};

auto tClose = test("Window/closingDuringABuildEndsIt") = []
{
    auto folders = Folders {};
    const auto exitCode = Apps::run<ClosedWhileBuilding>(Graphics::WindowOptions {},
                                                         &std::as_const(folders));

    check(exitCode == 0);
    check(!folders.isEndlessSourceBeingCompiled());
    check(folders.hasNoBuilds());
};

auto tTyping = test("Window/typedTextCanBeUndoneAndRedone") = []
{
    auto view = MainView {};
    view.source.setText({});

    view.dispatchKeyEvent(Keys::plain(KeyCode::X, "x"));
    check(view.source.text() == "x");

    view.dispatchKeyEvent(Keys::shortcut(KeyCode::Z));
    check(view.source.text().empty());

    view.dispatchKeyEvent(Keys::shiftShortcut(KeyCode::Z));
    check(view.source.text() == "x");
};

auto tReadOnly = test("Window/logCanBeSelectedButNotChanged") = []
{
    auto view = MainView {};
    view.log.append("one\n");
    view.log.append("two\n");
    view.log.focus();

    view.dispatchKeyEvent(Keys::shortcut(KeyCode::A));
    check(view.log.editor().selectedText() == "one\ntwo\n");

    view.dispatchKeyEvent(Keys::shortcut(KeyCode::X));
    view.dispatchKeyEvent(Keys::shortcut(KeyCode::Z));
    view.dispatchKeyEvent(Keys::plain(KeyCode::X, "x"));
    check(view.log.text() == "one\ntwo\n");
};
