#include "LivePane.h"

#include <cmath>

namespace WebViewDemo
{
using namespace eacp;
using EmbeddedCompiler::StatusTone;

namespace
{
constexpr auto messagesShareBelowView = 0.45f;

const auto errorColour = Graphics::Color {0.95f, 0.48f, 0.46f};
const auto warningColour = Graphics::Color {0.95f, 0.75f, 0.40f};

ecode::TextTheme getMessagesTheme(const Graphics::Color& colour)
{
    auto theme = ecode::TextTheme {};
    theme.background = {0.085f, 0.09f, 0.11f};
    theme.text = colour;

    // The editor view draws a caret whether or not it has the keyboard.
    theme.caret = {0.f, 0.f, 0.f, 0.f};
    theme.currentLine = {0.f, 0.f, 0.f, 0.f};
    theme.currentLineNumber = theme.lineNumber;

    return theme;
}
} // namespace

LivePane::LivePane(Graphics::View& owner)
{
    messages.setReadOnly(true);
    messages.setWordWrap(true);

    toolbar.root.executable.setVisible(false);
    toolbar.root.build.button.onClick = [this] { onBuild(); };
    toolbar.root.cancel.button.onClick = [this] { cancel(); };

    viewPane.onState = [this](const ViewState& state) { update(state); };
    viewPane.onSave = [this] { onBuild(); };

    owner.addChildren({toolbar, messages});
    messages.setVisible(false);
}

void LivePane::build(const SourceFiles& files)
{
    viewPane.show(files);
    showProgress(EmbeddedCompiler::getBuildingState());
}

void LivePane::cancel()
{
    viewPane.cancel();
    showStatus("Cancelled", StatusTone::neutral);
}

void LivePane::showProblem(const std::string& text)
{
    viewPane.cancel();
    showStatus("Nothing to compile", StatusTone::bad);
    showMessages(text, errorColour);
}

void LivePane::update(const ViewState& state)
{
    if (state.type == "downloading")
    {
        showProgress(EmbeddedCompiler::getDownloadingState(
            {.loaded = (int64_t) state.loaded, .total = (int64_t) state.total}));
        return;
    }

    if (state.type == "building")
    {
        showProgress(EmbeddedCompiler::getBuildingState());
        return;
    }

    if (state.type == "shown")
    {
        hasView = true;
        showStatus("Shown: edit the source, then press Ctrl+S or Cmd+S",
                   StatusTone::good);
        showMessages(state.text, warningColour);
        return;
    }

    if (state.type == "runtimeError")
        showStatus("The view has failed and stands still", StatusTone::bad);
    else if (state.type == "compileError")
        showStatus("The source has errors", StatusTone::bad);
    else
        showStatus("The view did not load", StatusTone::bad);

    showMessages(state.text, errorColour);
}

void LivePane::showStatus(const std::string& text, StatusTone tone)
{
    toolbar.root.show({.status = text, .tone = tone});
}

void LivePane::showProgress(EmbeddedCompiler::BuildState state)
{
    state.canBuild = true;
    toolbar.root.show(state);
}

void LivePane::showMessages(const std::string& text, const Graphics::Color& colour)
{
    messages.setTheme(getMessagesTheme(colour));
    messages.setText(text);
    messages.editorWidget().wake();
    messages.setVisible(!text.empty());
    layOut();
}

void LivePane::setBounds(const Graphics::Rect& bounds)
{
    area = bounds;
    layOut();
}

void LivePane::layOut()
{
    auto room = area;

    // Without a View the next one starts in front of the messages, and hides them only once
    // it is shown.
    if (!hasView)
        messages.setBounds(room);
    else if (messages.isVisible())
        messages.setBounds(
            room.removeFromBottom(std::round(room.h * messagesShareBelowView)));

    viewPane.setBounds(room);
}
} // namespace WebViewDemo
