#include "ReloadPanel.h"

namespace ReloadDemo
{
using namespace eacp;

namespace
{
constexpr auto margin = 16.f;
constexpr auto lineHeight = 24.f;

const auto errorColour = Graphics::Color {0.95f, 0.48f, 0.46f};
const auto attentionColour = Graphics::Color {0.95f, 0.75f, 0.40f};

std::string getSourceText(const EmbeddedCompiler::PluginSettings& settings)
{
    if (settings.watchedFiles.empty())
        return {};

    return settings.watchedFiles[0].str();
}
} // namespace

ReloadPanel::ReloadPanel(const EmbeddedCompiler::PluginSettings& settings)
    : source(getSourceText(settings))
{
    source.setThemeColour(UI::ThemeKeys::dimText);

    error.setMultiLine(true);
    error.setReadOnly(true);
    error.setColour(errorColour);

    // Makes them visible.
    addChildren({editorState, source, error, status});
    error.setVisible(false);
}

void ReloadPanel::showEditorState(const std::string& text, bool needsAttention)
{
    editorState.setText(text);

    if (needsAttention)
        editorState.setColour(attentionColour);
    else
        editorState.setThemeColour(UI::ThemeKeys::text);
}

void ReloadPanel::showBuildState(const EmbeddedCompiler::ReloadablePlugin& plugin)
{
    using State = EmbeddedCompiler::ReloadablePlugin::State;

    // The whole error is in the box, and too long for the status line.
    if (plugin.getState() == State::BuildFailed && !plugin.getError().empty())
        status.setText("Build failed");
    else
        status.setText(plugin.describeState());
}

void ReloadPanel::showError(const std::string& text)
{
    error.setText(text);
    error.setCaretPosition(0);
    error.setVisible(!text.empty());
    resized();
}

ReloadPanel::Areas ReloadPanel::getAreas(const Graphics::Rect& bounds) const
{
    auto areas = Areas {};
    auto area = bounds.inset(margin);

    areas.editorState = area.removeFromTop(lineHeight);
    areas.source = area.removeFromTop(lineHeight);
    areas.status = area.removeFromBottom(lineHeight);

    if (error.isVisible())
        areas.error = area.removeFromBottom(area.h * errorShare);

    areas.content = area;
    return areas;
}

Graphics::Rect ReloadPanel::getContentArea(const Graphics::Rect& bounds) const
{
    return getAreas(bounds).content;
}

void ReloadPanel::resized()
{
    const auto areas = getAreas(getLocalBounds());

    editorState.setBounds(areas.editorState);
    source.setBounds(areas.source);
    status.setBounds(areas.status);

    if (error.isVisible())
        error.setBounds(areas.error);
}
} // namespace ReloadDemo
