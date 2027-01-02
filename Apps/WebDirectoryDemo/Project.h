#pragma once

#include <WebViewDemo/ViewPane.h>

#include <map>
#include <optional>
#include <string>

namespace WebDirectoryDemo
{
// The text for each path, which is relative to the project's folder and has / between
// names.
using Files = WebViewDemo::SourceFiles;

// The same for files that are not all there: nothing stands for one that is not.
using Changes = std::map<std::string, std::optional<std::string>>;

// The files that Apps/DirectoryDemo starts with.
[[nodiscard]] Files getStarterFiles();

// The one that makes the view, as far as its text tells, or else the first one. Empty
// without any files.
[[nodiscard]] std::string getFirstToEdit(const Files& files);

// The files as they are edited, and as they were last stored.
class Project
{
public:
    Project() = default;

    // None of the files count as stored before setStored().
    explicit Project(const Files& filesToEdit);

    [[nodiscard]] const Files& getFiles() const;
    [[nodiscard]] const Files& getStored() const;
    [[nodiscard]] bool isUnsaved(const std::string& path) const;

    // Also when a file was added or removed since.
    [[nodiscard]] bool hasUnsaved() const;

    // What saving has to do for the files to be stored.
    [[nodiscard]] Changes getChanges() const;

    void setStored(const Files& filesInStore);
    void setStored(const Changes& changesInStore);

    // For a store that others changed. Files take the new text, or go, unless they have
    // unsaved text. Returns those that have, and were changed.
    eacp::Vector<std::string> takeStored(const Files& filesInStore);

    // Adds the file if there is none.
    void setText(const std::string& path, const std::string& text);

    // Adds an empty file. Returns why it cannot be added, for people, or an empty text.
    [[nodiscard]] std::string add(const std::string& path);
    void remove(const std::string& path);

private:
    Files files;
    Files stored;
};
} // namespace WebDirectoryDemo
