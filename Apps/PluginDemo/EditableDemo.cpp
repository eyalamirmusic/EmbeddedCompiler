#include "EditableDemo.h"

namespace PluginDemo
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

EditableDemo::EditableDemo(const EmbeddedCompiler::PluginSettings& settings)
    : editor(getSource(settings))
    , demo(UI::HostOptions {}, settings)
{
    editor.onTextChanged = [this] { showEditorState(); };
    showEditorState();

    addChildren({editor, demo});
    editor.focus();
}

void EditableDemo::showEditorState()
{
    const auto state = editor.getState();

    demo.root.showEditorState(describe(state), state != SourceEditor::State::saved);
}

void EditableDemo::resized()
{
    auto area = getLocalBounds();

    editor.setBounds(area.removeFromLeft(area.w * editorShare));
    demo.setBounds(area);
}

void EditableDemo::keyDown(const Graphics::KeyEvent& event)
{
    if (EmbeddedCompiler::getCommand(event) == EmbeddedCompiler::Command::save)
        editor.saveFile();
    else
        passKeyOn();
}

void* EditableDemo::nativeFocusTarget()
{
    return editor.getHandle();
}
} // namespace PluginDemo
