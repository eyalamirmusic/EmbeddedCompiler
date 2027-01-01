#include "SourceEditor.h"

namespace ReloadDemo
{
using namespace eacp;

namespace
{
#if defined(__APPLE__)
const auto saveKeys = std::string {"Cmd+S"};
#else
const auto saveKeys = std::string {"Ctrl+S"};
#endif
} // namespace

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
} // namespace ReloadDemo
