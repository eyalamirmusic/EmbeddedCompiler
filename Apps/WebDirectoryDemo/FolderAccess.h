#pragma once

#include "Project.h"

#include <EmbeddedCompiler/HotReload/SourceFolderRules.h>

#include <functional>
#include <string>

// The functions of FolderAccess.js, which explains them.
namespace WebDirectoryDemo
{
// The C++ files of a folder on the user's computer.
struct FolderContent
{
    // For the functions below, until closeFolder().
    int folder = 0;
    std::string name;

    // Empty unless all of them were read.
    Files files;
    bool isComplete = false;
    EmbeddedCompiler::SourceFolderCounts counts;

    // What the browser says when it cannot read the folder.
    std::string readError;

    // Whether the user lets the browser write to it.
    bool canSave = false;
};

struct ChosenFolder
{
    // Without these two a folder was opened.
    bool isCancelled = false;
    std::string error;

    FolderContent content;
};

using OnFolderChosen = std::function<void(const ChosenFolder&)>;

// Otherwise the browser can only copy one.
[[nodiscard]] bool canEditFolders();

// To be called from a click. Each opens one folder.
void chooseFolder(const OnFolderChosen& onChosen);
void chooseNewFolder(const Files& starter, const OnFolderChosen& onChosen);
void chooseFolderToCopy(const OnFolderChosen& onChosen);

struct SavedFile
{
    std::string path;

    // What is in the file now. Nothing if there is none.
    std::optional<std::string> text;

    // saved, changed when others changed it first, or failed.
    std::string state;
    std::string message;
};

struct SavedFolder
{
    bool canSave = false;
    std::vector<SavedFile> files;
};

// Each of the changes expects the text in the files that are stored.
void saveFolder(int folder,
                const Changes& changes,
                const Files& stored,
                const std::function<void(const SavedFolder&)>& onSaved);

void watchFolder(int folder,
                 const std::function<void(const FolderContent&)>& onChanged);

// No function that was given for this folder is called after this.
void closeFolder(int folder);

void download(const std::string& name, const Files& files);
} // namespace WebDirectoryDemo
