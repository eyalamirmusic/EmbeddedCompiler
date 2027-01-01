#include "EditableSource.h"

namespace ReloadDemo
{
using namespace eacp;

namespace
{
constexpr auto editorShare = 0.55f;

#if defined(__APPLE__)
const auto saveKeys = std::string {"Cmd+S"};
#else
const auto saveKeys = std::string {"Ctrl+S"};
#endif

std::string describe(SourceEditor::State state)
{
    using State = SourceEditor::State;

    switch (state)
    {
        case State::saved:
            return "Edit the plugin and press " + saveKeys + " to save";

        case State::unsaved:
            return "Unsaved changes: press " + saveKeys + " to save";

        case State::changedOnDisk:
            return "The file changed on disk: " + saveKeys + " overwrites it";

        case State::saveFailed:
            return "Could not save: your changes are only here";

        case State::notOpened:
            return "Could not open the file";
    }

    return {};
}

FilePath getSource(const EmbeddedCompiler::PluginSettings& settings)
{
    return settings.watchedFiles.empty() ? FilePath {} : settings.watchedFiles[0];
}
} // namespace

EditableSource::EditableSource(const EmbeddedCompiler::PluginSettings& settings)
    : editor(getSource(settings))
{
}

void EditableSource::setDemo(Graphics::View& viewToUse, ReloadPanel& panelToUse)
{
    demoView = &viewToUse;
    panel = &panelToUse;

    editor.onTextChanged = [this] { showEditorState(); };
    showEditorState();

    addChildren({editor, *demoView});
    editor.focus();
}

void EditableSource::showEditorState()
{
    const auto state = editor.getState();

    panel->showEditorState(describe(state), state != SourceEditor::State::saved);
}

void EditableSource::resized()
{
    auto area = getLocalBounds();

    editor.setBounds(area.removeFromLeft(area.w * editorShare));

    if (demoView != nullptr)
        demoView->setBounds(area);
}

void EditableSource::keyDown(const Graphics::KeyEvent& event)
{
    if (EmbeddedCompiler::getCommand(event) == EmbeddedCompiler::Command::save)
        editor.saveFile();
    else
        passKeyOn();
}

void* EditableSource::nativeFocusTarget()
{
    return editor.getHandle();
}
} // namespace ReloadDemo
