#pragma once

#include "ReloadPanel.h"
#include "SourceEditor.h"

namespace ReloadDemo
{
// The content of a demo's window: the plugin's source, and beside it the demo of the
// plugin. Saving only writes the file, which the plugin watches.
class EditableSource : public eacp::Graphics::View
{
public:
    // Edits the first of the watched files.
    explicit EditableSource(const EmbeddedCompiler::PluginSettings& settings);

    void resized() override;
    void keyDown(const eacp::Graphics::KeyEvent& event) override;
    void* nativeFocusTarget() override;

    SourceEditor editor;

protected:
    // For the constructor of the class that has them. The panel tells of the editor's
    // state.
    void setDemo(eacp::Graphics::View& viewToUse, ReloadPanel& panelToUse);

private:
    void showEditorState();

    eacp::Graphics::View* demoView = nullptr;
    ReloadPanel* panel = nullptr;
};
} // namespace ReloadDemo
