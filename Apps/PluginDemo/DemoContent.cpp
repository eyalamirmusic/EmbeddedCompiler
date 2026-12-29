#include "DemoContent.h"

namespace PluginDemo
{
using namespace eacp;

namespace
{
constexpr auto margin = 16.f;
constexpr auto lineHeight = 24.f;
constexpr auto errorShare = 0.45f;
constexpr auto messageFontSize = 44.f;

const auto errorColour = Graphics::Color {0.95f, 0.48f, 0.46f};
const auto attentionColour = Graphics::Color {0.95f, 0.75f, 0.40f};

std::string getSourceText(const EmbeddedCompiler::PluginSettings& settings)
{
    if (settings.watchedFiles.empty())
        return {};

    return settings.watchedFiles[0].str();
}
} // namespace

DemoContent::DemoContent(const EmbeddedCompiler::PluginSettings& settings)
    : source(getSourceText(settings))
    , plugin(settings)
{
    message.setFontSize(messageFontSize);
    message.setJustification(UI::Justification::Centred);
    source.setThemeColour(UI::ThemeKeys::dimText);

    error.setMultiLine(true);
    error.setReadOnly(true);
    error.setColour(errorColour);

    addChildren({editorState, source, message, error, status});

    plugin.onStateChanged = [this] { update(); };
    showError({});
    update();
}

void DemoContent::showEditorState(const std::string& text, bool needsAttention)
{
    editorState.setText(text);

    if (needsAttention)
        editorState.setColour(attentionColour);
    else
        editorState.setThemeColour(UI::ThemeKeys::text);
}

void DemoContent::update()
{
    using State = EmbeddedCompiler::ReloadablePlugin::State;

    // The whole error is in the box, and too long for the status line.
    if (plugin.getState() == State::BuildFailed && !plugin.getError().empty())
        status.setText("Build failed");
    else
        status.setText(plugin.describeState());

    if (plugin.getState() == State::Loaded)
        showMessage();
    else if (plugin.getState() != State::Building)
        showError(plugin.getError());
}

void DemoContent::showMessage()
{
    const auto result = plugin.callText("getMessage");

    if (result.succeeded)
    {
        message.setText(result.text);
        showError({});
    }
    else
    {
        showError("getMessage: " + result.text);
    }
}

void DemoContent::showError(const std::string& text)
{
    error.setText(text);
    error.setCaretPosition(0);
    error.setVisible(!text.empty());
    resized();
}

void DemoContent::resized()
{
    auto area = getLocalBounds().inset(margin);

    editorState.setBounds(area.removeFromTop(lineHeight));
    source.setBounds(area.removeFromTop(lineHeight));
    status.setBounds(area.removeFromBottom(lineHeight));

    if (error.isVisible())
        error.setBounds(area.removeFromBottom(area.h * errorShare));

    message.setBounds(area);
}
} // namespace PluginDemo
