#pragma once

#include <EmbeddedCompiler/Window/CodePane.h>

#include <eacp/Core/Utils/FileWatcher.h>

namespace ReloadDemo
{
// Edits one C++ file, and follows what others write to it. Text that is not saved is
// never replaced. onTextChanged is also called when the state changes.
class SourceEditor final : public EmbeddedCompiler::CodePane
{
public:
    enum class State
    {
        saved,
        unsaved,

        // As well as here. The next saveFile() overwrites the other text.
        changedOnDisk,
        saveFailed,

        // The editor is read-only until the file can be read.
        notOpened
    };

    explicit SourceEditor(const eacp::FilePath& fileToEdit);

    [[nodiscard]] State getState() const;

    // Does not overwrite a change by others before getState() has told of it.
    void saveFile();

private:
    void readChangesOnDisk();

    eacp::FilePath path;
    bool saveFailed = false;
    eacp::Files::FileWatcher watcher;
};

// One line of text, for people.
[[nodiscard]] std::string describe(SourceEditor::State state);
} // namespace ReloadDemo
