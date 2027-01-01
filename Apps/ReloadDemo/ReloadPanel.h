#pragma once

#include <EmbeddedCompiler/HotReload/ReloadablePlugin.h>

#include <eacp/UI/UI.h>

#include <string>

namespace ReloadDemo
{
// Lines about the editor, the source and the build, and a box with the last error.
// Between them is room for what the plugin makes.
struct ReloadPanel : eacp::UI::Component
{
    explicit ReloadPanel(const EmbeddedCompiler::PluginSettings& settings);

    void showEditorState(const std::string& text, bool needsAttention);
    void showBuildState(const EmbeddedCompiler::ReloadablePlugin& plugin);

    // An empty text hides the box.
    void showError(const std::string& text);

    // The room for the content when this panel has these bounds.
    [[nodiscard]] eacp::Graphics::Rect
        getContentArea(const eacp::Graphics::Rect& bounds) const;

    void resized() override;

    eacp::UI::Label editorState;
    eacp::UI::Label source;
    eacp::UI::Label status;
    eacp::UI::TextEditor error;

    // Of the room between the lines, while there is an error.
    float errorShare = 0.45f;

private:
    struct Areas
    {
        eacp::Graphics::Rect editorState;
        eacp::Graphics::Rect source;
        eacp::Graphics::Rect content;
        eacp::Graphics::Rect error;
        eacp::Graphics::Rect status;
    };

    [[nodiscard]] Areas getAreas(const eacp::Graphics::Rect& bounds) const;
};
} // namespace ReloadDemo
