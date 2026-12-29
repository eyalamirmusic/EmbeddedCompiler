#include "Keys.h"
#include "MenuKeys.h"

#include <EmbeddedCompiler/Window/MainWindow.h>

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

#ifdef __APPLE__
constexpr auto librarySucceeded = "Succeeded: main.dylib";
#else
constexpr auto librarySucceeded = "Succeeded: main.so";
#endif

// macOS focus is the NSWindow's first responder, and these tests have no window.
#ifdef __APPLE__
constexpr auto canFocusWithoutAWindow = false;
#else
constexpr auto canFocusWithoutAWindow = true;
#endif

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

std::string getLastLogLine(const MainView& view)
{
    const auto text = view.log.text();
    return text.substr(text.rfind('\n') + 1);
}

// Empty when the log does not end with a built file.
FilePath getBuiltFile(const MainView& view)
{
    constexpr auto prefix = std::string_view {"Built "};
    const auto line = getLastLogLine(view);

    if (!line.starts_with(prefix))
        return {};

    return line.substr(prefix.size());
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

// False when there was nothing to close it with.
using CloseWindow = std::function<bool(Graphics::Window& window)>;

struct ClosedWhileBuilding
{
    ClosedWhileBuilding(const Folders* folders, const CloseWindow& closeToUse)
        : close(closeToUse)
        , content({}, folders->settings())
    {
        content.view.log.onTextChanged = [this]
        {
            if (!isClosing && hasStarted(content.view))
            {
                isClosing = true;
                Threads::callAsync([this] { closeOrFail(); });
            }
        };

        content.view.source.setText(folders->endlessSource());
        content.view.build();
    }

    void closeOrFail()
    {
        if (!close(content.window))
            Apps::quit(1);
    }

    CloseWindow close;
    bool isClosing = false;
    MainWindow content;
};

void checkClosingEndsTheBuild(const CloseWindow& close)
{
    auto folders = Folders {};
    const auto exitCode =
        Apps::run<ClosedWhileBuilding>(&std::as_const(folders), close);

    check(exitCode == 0);
    check(!folders.isEndlessSourceBeingCompiled());
    check(folders.hasNoBuilds());
}
} // namespace

auto tSample = test("Window/shortcutBuildsTheSampleAsALibrary") = []
{
    auto folders = Folders {};
    auto view = MainView {folders.settings()};

    check(!canFocusWithoutAWindow || view.source.hasFocus());
    check(view.source.dispatchKeyEvent(Keys::shortcut(KeyCode::B)));
    check(view.isBuilding());
    check(getStatus(view) == "Building...");
    check(!view.toolbar.root.build.isEnabled());
    check(view.toolbar.root.cancel.isEnabled());

    check(waitForTheEnd(view));

    check(getStatus(view) == librarySucceeded);
    check(view.log.text() == getLastLogLine(view));
    check(view.toolbar.root.build.isEnabled());
    check(!view.toolbar.root.cancel.isEnabled());

    auto library = Plugins::DynamicLibrary {getBuiltFile(view).str()};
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

    check(getStatus(view) == "Succeeded: main");

    const auto program = Processes::run(getBuiltFile(view).str());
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
    check(getBuiltFile(view).empty());

    view.source.setText("int first = 1;\n");
    view.build();
    check(view.log.text().empty());
    check(waitForTheEnd(view));

    check(getStatus(view) == librarySucceeded);
    check(view.log.text() == getLastLogLine(view));
    check(Files::isFile(getBuiltFile(view)));
};

auto tBuiltFile = test("Window/logEndsWithTheBuiltFile") = []
{
    auto folders = Folders {};
    auto view = MainView {folders.settings()};

    view.source.setText("#warning careful\n");
    view.build();
    check(waitForTheEnd(view));

    check(getStatus(view) == librarySucceeded);
    check(view.log.text().starts_with("main.cpp:1:"));
    check(getBuiltFile(view).str().starts_with(folders.builds.str()));
    check(Files::isFile(getBuiltFile(view)));
};

auto tFullLog = test("Window/fullLogStillEndsWithTheBuiltFile") = []
{
    auto folders = Folders {};
    auto view = MainView {folders.settings()};

    view.source.setText("#define A \"0123456789\"\n"
                        "#define B A A A A A A A A A A\n"
                        "#define C B B B B B B B B B B\n"
                        "#define D C C C C C C C C C C\n"
                        "#define E D D D D D D D D D D\n"
                        "#define F E E E E E E E E E E\n"
                        "#pragma message(F)\n"
                        "#pragma message(F)\n");
    view.build();
    check(waitForTheEnd(view));

    check(getStatus(view) == librarySucceeded);
    check(view.log.text().find(LogLimiter::notice) != std::string::npos);
    check(Files::isFile(getBuiltFile(view)));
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
    checkClosingEndsTheBuild(
        [](auto&)
        {
            Apps::quit();
            return true;
        });
};

#ifdef __APPLE__
auto tMenuQuit = test("Window/quitInTheMenuEndsTheBuild") = []
{ checkClosingEndsTheBuild([](auto&) { return MenuKeys::press("q"); }); };

auto tMenuClose = test("Window/closeInTheMenuEndsTheBuild") = []
{
    checkClosingEndsTheBuild([](auto& window)
                             { return MenuKeys::sendAction("w", window); });
};

auto tMenuShortcuts = test("Window/menuLeavesTheEditorsShortcuts") = []
{
    struct PressesKeys
    {
        PressesKeys()
        {
            for (const auto* key: {"b", "\r", "s", "x", "c", "v", "a", "z", "y"})
                check(!MenuKeys::press(key));

            check(!MenuKeys::press("z", true));
            check(MenuKeys::press("q"));
        }

        MainWindow content;
    };

    check(Apps::run<PressesKeys>() == 0);
};
#endif

auto tTyping = test("Window/typedTextCanBeUndoneAndRedone") = []
{
    auto view = MainView {};
    view.source.setText({});

    view.source.dispatchKeyEvent(Keys::plain(KeyCode::X, "x"));
    check(view.source.text() == "x");

    view.source.dispatchKeyEvent(Keys::shortcut(KeyCode::Z));
    check(view.source.text().empty());

    view.source.dispatchKeyEvent(Keys::shiftShortcut(KeyCode::Z));
    check(view.source.text() == "x");
};

auto tReadOnly = test("Window/logCanBeSelectedButNotChanged") = []
{
    auto view = MainView {};
    view.log.append("one\n");
    view.log.append("two\n");

    if (canFocusWithoutAWindow)
        view.log.focus();

    view.log.dispatchKeyEvent(Keys::shortcut(KeyCode::A));
    check(view.log.editor().selectedText() == "one\ntwo\n");

    view.log.dispatchKeyEvent(Keys::shortcut(KeyCode::X));
    view.log.dispatchKeyEvent(Keys::shortcut(KeyCode::Z));
    view.log.dispatchKeyEvent(Keys::plain(KeyCode::X, "x"));
    check(view.log.text() == "one\ntwo\n");
};
