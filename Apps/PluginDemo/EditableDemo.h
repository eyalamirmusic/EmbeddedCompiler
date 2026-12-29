#pragma once

#include "DemoContent.h"
#include "SourceEditor.h"

namespace PluginDemo
{
// The content of the window: the plugin's source, and beside it what the plugin
// returns. Saving only writes the file, which the plugin watches.
class EditableDemo final : public eacp::Graphics::View
{
public:
    // Edits the first of the watched files.
    explicit EditableDemo(const EmbeddedCompiler::PluginSettings& settings);

    void resized() override;
    void keyDown(const eacp::Graphics::KeyEvent& event) override;
    void* nativeFocusTarget() override;

    SourceEditor editor;
    DemoView demo;

private:
    void showEditorState();
};
} // namespace PluginDemo
