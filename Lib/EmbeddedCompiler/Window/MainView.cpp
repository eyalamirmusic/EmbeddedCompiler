#include "MainView.h"

#include <ECodeSyntax/SyntaxHighlighter.h>

#include <utility>

namespace EmbeddedCompiler
{
using namespace eacp;

namespace
{
constexpr auto sourceShare = 0.68f;

constexpr auto sample = R"(#include <iostream>
#include <string>

extern "C" int answer()
{
    return 42;
}

int main()
{
    const auto text = std::string {"The answer is "};
    std::cout << text << answer() << "\n";
}
)";

OwningPointer<ecode::Highlighter> makeHighlighter()
{
    auto highlighter = makeOwned<ecode::SyntaxHighlighter>(
        ecode::SyntaxHighlighter::frameParseBudget);

    if (!highlighter->isValid())
        return {};

    return OwningPointer<ecode::Highlighter> {std::move(highlighter)};
}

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
    source.setHighlighter(makeHighlighter());
    source.setText(sample);

    log.setReadOnly(true);
    log.setWordWrap(true);
    log.setTheme(getLogTheme());

    toolbar.root.executable.setChecked(settings.output == BuildOutput::executable);
    toolbar.root.build.button.onClick = [this] { build(); };
    toolbar.root.cancel.button.onClick = [this] { cancel(); };

    builder.onOutput = [this](std::string_view lines)
    {
        const auto shown = logLimiter.add(lines);

        if (!shown.empty())
            log.append(shown);
    };

    builder.onFinished = [this](const BuildResult& result) { finish(result); };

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
}

bool MainView::isBuilding() const
{
    return builder.isRunning();
}

void MainView::finish(const BuildResult& result)
{
    toolbar.root.show(getFinishedState(result, builder.settings));

    if (result.status == BuildStatus::succeeded)
        showBuiltFile(result.file);
}

void MainView::showBuiltFile(const FilePath& file)
{
    const auto output = log.text();
    const auto isInsideALine = !output.empty() && !output.ends_with('\n');

    log.append(Strings::format("{}Built {}", isInsideALine ? "\n" : "", file.str()));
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
