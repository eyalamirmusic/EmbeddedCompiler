#include "LiveViewDemo.h"

#include <ResEmbed/ResEmbed.h>

#include <cmath>

namespace WebViewDemo
{
using namespace eacp;
using EmbeddedCompiler::Command;
using EmbeddedCompiler::StatusTone;

namespace
{
constexpr auto editorShare = 0.55f;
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

LiveViewDemo::LiveViewDemo()
{
    source.highlightCpp();
    source.setText(ResEmbed::get("Views.cpp", "ViewDemo").toString());

    messages.setReadOnly(true);
    messages.setWordWrap(true);

    toolbar.root.executable.setVisible(false);
    toolbar.root.build.button.onClick = [this] { build(); };
    toolbar.root.cancel.button.onClick = [this] { cancel(); };

    viewPane.onState = [this](const ViewState& state) { update(state); };
    viewPane.onSave = [this] { build(); };

    addChildren({toolbar, source, messages});
    messages.setVisible(false);
    source.focus();
    build();
}

void LiveViewDemo::build()
{
    viewPane.show(source.text());
    showProgress(EmbeddedCompiler::getBuildingState());
}

void LiveViewDemo::cancel()
{
    viewPane.cancel();
    showStatus("Cancelled", StatusTone::neutral);
}

void LiveViewDemo::update(const ViewState& state)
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

void LiveViewDemo::showStatus(const std::string& text, StatusTone tone)
{
    toolbar.root.show({.status = text, .tone = tone});
}

void LiveViewDemo::showProgress(EmbeddedCompiler::BuildState state)
{
    state.canBuild = true;
    toolbar.root.show(state);
}

void LiveViewDemo::showMessages(const std::string& text,
                                const Graphics::Color& colour)
{
    messages.setTheme(getMessagesTheme(colour));
    messages.setText(text);
    messages.editorWidget().wake();
    messages.setVisible(!text.empty());
    resized();
}

void LiveViewDemo::resized()
{
    auto area = getLocalBounds();

    toolbar.setBounds(area.removeFromTop(EmbeddedCompiler::Toolbar::height));
    source.setBounds(area.removeFromLeft(std::round(area.w * editorShare)));

    // Without a View the next one starts in front of the messages, and hides them only once
    // it is shown.
    if (!hasView)
        messages.setBounds(area);
    else if (messages.isVisible())
        messages.setBounds(
            area.removeFromBottom(std::round(area.h * messagesShareBelowView)));

    viewPane.setBounds(area);
}

void LiveViewDemo::keyDown(const Graphics::KeyEvent& event)
{
    const auto command = EmbeddedCompiler::getCommand(event);

    if (command != Command::build && command != Command::save)
        passKeyOn();
    else if (!event.isRepeat)
        build();
}

void* LiveViewDemo::nativeFocusTarget()
{
    return source.getHandle();
}
} // namespace WebViewDemo
