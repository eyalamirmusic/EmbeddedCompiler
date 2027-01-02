#include "FolderStore.h"

#include <eacp/Core/Utils/FilePath.h>

namespace WebDirectoryDemo
{
using namespace eacp;

namespace
{
StoreContent getStoreContent(const FolderContent& content)
{
    if (!content.readError.empty())
        return {{}, "The folder could not be read: " + content.readError};

    const auto error = EmbeddedCompiler::getSourceFolderError(content.counts);

    if (!content.isComplete)
        return {{}, error};

    return {content.files, error};
}

// A removed file stays when it could not be saved that it is gone. An empty new one is not
// worth more than the file that was there already.
bool takesTextOfStore(const Project& project, const std::string& path)
{
    const auto& files = project.getFiles();
    const auto file = files.find(path);

    return file == files.end()
           || (file->second.empty() && !project.getStored().contains(path));
}

SaveResult getResult(const SavedFolder& saved, const Project& project)
{
    auto result = SaveResult {};
    auto others = 0;

    const auto addError = [&](const std::string& error)
    {
        if (result.error.empty())
            result.error = error;
        else
            ++others;
    };

    for (const auto& file: saved.files)
    {
        result.stored[file.path] = file.text;

        if (file.state == "saved")
            continue;

        const auto isRestored = file.text && takesTextOfStore(project, file.path);

        if (isRestored)
            result.restored[file.path] = *file.text;

        if (file.state == "failed")
            addError("Not saved: " + file.path + "\n" + file.message);
        else if (isRestored)
            addError("Kept: " + file.path + "\nIt has another text on the disk");
        else if (project.getFiles().contains(file.path))
            result.conflicts.push_back(file.path);
    }

    if (others > 0)
        result.error += " (and " + std::to_string(others) + " more)";

    return result;
}

SaveResult getRefusedResult(const Project& project)
{
    auto result = SaveResult {};
    result.error = "Not saved\nThe browser may not write to the folder";

    for (const auto& [path, text]: project.getStored())
        if (!project.getFiles().contains(path))
            result.restored[path] = text;

    return result;
}
} // namespace

FolderStore::FolderStore(const FolderContent& contentToUse, Kind kindToUse)
    : content(contentToUse)
    , kind(kindToUse)
{
}

FolderStore::~FolderStore()
{
    closeFolder(content.folder);
}

ProjectStore::Kind FolderStore::getKind() const
{
    return kind;
}

ProjectStore::Place FolderStore::getPlace() const
{
    if (kind == Kind::copy)
        return {"Copy of " + content.name};

    if (content.canSave)
        return {content.name};

    return {"Cannot save to " + content.name, true};
}

void FolderStore::load(const std::function<void(const StoreContent&)>& onLoaded)
{
    onLoaded(getStoreContent(content));
}

void FolderStore::save(const Project& project,
                       const std::function<void(const SaveResult&)>& onSaved)
{
    const auto changes = project.getChanges();

    if (kind == Kind::copy)
    {
        auto result = SaveResult {};

        // There is no way to download that a file is gone.
        for (const auto& [path, text]: changes)
            if (!text)
                result.stored[path] = {};

        onSaved(result);
        return;
    }

    if (changes.empty())
    {
        onSaved({});
        return;
    }

    saveFolder(content.folder,
               changes,
               project.getStored(),
               [this, project, onSaved](const SavedFolder& saved)
               {
                   content.canSave = saved.canSave;
                   onSaved(saved.canSave ? getResult(saved, project)
                                         : getRefusedResult(project));
               });
}

void FolderStore::watch(const std::function<void(const StoreContent&)>& onChanged)
{
    if (kind == Kind::folder)
        watchFolder(content.folder,
                    [onChanged](const FolderContent& changed)
                    { onChanged(getStoreContent(changed)); });
}

std::string FolderStore::checkNewFile(const std::string& path) const
{
    using namespace EmbeddedCompiler;

    const auto file = FilePath {path};

    if (!file.hasExtension(sourceExtensions) && !file.hasExtension(headerExtensions))
        return "Name a C++ file, such as New.cpp";

    const auto folders = "/" + path;

    if (folders.find("/.") != std::string::npos
        || folders.find("/" + std::string {cmakeFilesFolder} + "/")
               != std::string::npos)
        return "Files in such a folder are not listed";

    return {};
}
} // namespace WebDirectoryDemo
