#include "MainView.h"

namespace EmbeddedCompiler
{
using namespace eacp;

namespace
{
constexpr auto sourceShare = 0.68f;

// A DLL exports only what asks for it.
#ifdef _WIN32
#define SAMPLE_EXPORT "__declspec(dllexport) "
#else
#define SAMPLE_EXPORT ""
#endif

constexpr auto sample = R"(#include <iostream>
#include <string>

extern "C" )" SAMPLE_EXPORT R"(int answer()
{
    return 42;
}

int main()
{
    const auto text = std::string {"The answer is "};
    std::cout << text << answer() << "\n";
}
)";

ecode::TextTheme getLogTheme()
{
    auto theme = ecode::TextTheme {};
    theme.background = {0.085f, 0.09f, 0.11f};

    // The editor view draws a caret whether or not it has the keyboard.
    theme.caret = {0.f, 0.f, 0.f, 0.f};
    theme.currentLine = {0.f, 0.f, 0.f, 0.f};
    theme.currentLineNumber = theme.lineNumber;

    return theme;
}
} // namespace

MainView::MainView(const BuildSettings& settings)
    : builder(settings)
{
    source.highlightCpp();
    source.setText(sample);

    log.setReadOnly(true);
    log.setWordWrap(true);
    log.setTheme(getLogTheme());

    toolbar.root.executable.setChecked(settings.output == BuildOutput::executable);
    toolbar.root.executable.setVisible(!canRunPrograms());
    toolbar.root.build.button.onClick = [this] { build(); };
    toolbar.root.cancel.button.onClick = [this] { cancel(); };

    builder.onDownload = [this](const DownloadProgress& progress)
    { toolbar.root.show(getDownloadingState(progress)); };
    builder.onOutput = [this](std::string_view lines) { showOutput(lines); };
    builder.onFinished = [this](const BuildResult& result) { finish(result); };

    program.onOutput = [this](std::string_view text) { showOutput(text); };
    program.onFinished = [this](const ProgramResult& result)
    { finishProgram(result); };

    addChildren({toolbar, source, log});
    source.focus();
}

void MainView::build()
{
    if (isBuilding())
        return;

    log.clear();
    logLimiter.reset();

    builder.settings.output = toolbar.root.executable.isChecked()
                                  ? BuildOutput::executable
                                  : BuildOutput::sharedLibrary;
    builder.build(source.text());
    toolbar.root.show(getBuildingState());
}

void MainView::cancel()
{
    builder.cancel();
    program.stop();
}

bool MainView::isBuilding() const
{
    return builder.isRunning() || program.isRunning();
}

void MainView::finish(const BuildResult& result)
{
    const auto succeeded = result.status == BuildStatus::succeeded;

    if (succeeded && canRunPrograms())
    {
        runProgram(result.file);
        return;
    }

    toolbar.root.show(getFinishedState(result, builder.settings));

    if (succeeded)
        showNote("Built " + result.file.str());
}

void MainView::runProgram(const FilePath& file)
{
    program.run(file);
    toolbar.root.show(getRunningState());
}

void MainView::finishProgram(const ProgramResult& result)
{
    const auto state = getEndedState(result);

    toolbar.root.show(state);
    showNote(Strings::format("[{}]", state.status));
}

void MainView::showOutput(std::string_view text)
{
    const auto shown = logLimiter.add(text);

    if (!shown.empty())
        log.append(shown);
}

void MainView::showNote(std::string_view text)
{
    const auto output = log.text();
    const auto isInsideALine = !output.empty() && !output.ends_with('\n');

    log.append(Strings::concat(isInsideALine ? "\n" : "", text));
}

void MainView::resized()
{
    auto area = getLocalBounds();

    toolbar.setBounds(area.removeFromTop(Toolbar::height));
    source.setBounds(area.removeFromTop(area.h * sourceShare));
    log.setBounds(area);
}

void MainView::keyDown(const Graphics::KeyEvent& event)
{
    if (getCommand(event) == Command::build)
        build();
    else
        passKeyOn();
}

void* MainView::nativeFocusTarget()
{
    return source.getHandle();
}
} // namespace EmbeddedCompiler
