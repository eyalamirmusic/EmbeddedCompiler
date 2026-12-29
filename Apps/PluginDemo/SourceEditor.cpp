#include "SourceEditor.h"

namespace PluginDemo
{
using namespace eacp;

SourceEditor::SourceEditor(const FilePath& fileToEdit)
    : path(fileToEdit)
    , watcher({path}, [this](const auto&) { readChangesOnDisk(); })
{
    highlightCpp();
    readChangesOnDisk();
}

SourceEditor::State SourceEditor::getState() const
{
    if (file().path().empty())
        return State::notOpened;

    if (saveFailed && file().isDirty())
        return State::saveFailed;

    if (file().isConflicted())
        return State::changedOnDisk;

    return file().isDirty() ? State::unsaved : State::saved;
}

void SourceEditor::saveFile()
{
    const auto mayOverwrite = file().isConflicted();
    readChangesOnDisk();

    const auto result =
        mayOverwrite && file().isDirty() ? file().saveOverwriting() : file().save();

    saveFailed = result == ecode::SaveResult::failed;
    onTextChanged();
}

void SourceEditor::readChangesOnDisk()
{
    if (file().path().empty())
    {
        setReadOnly(!loadFile(path));
        onTextChanged();
    }
    // Keeps unsaved text, and finds no change after saveFile().
    else if (file().pollDisk())
    {
        editorWidget().wake();
    }
}
} // namespace PluginDemo
