#include "Project.h"

#include <ResEmbed/ResEmbed.h>

namespace WebDirectoryDemo
{
namespace
{
// What checkPath() of RunCompiler.js refuses, and names that would be the same file as
// another one.
bool isPathOfFile(const std::string& path)
{
    auto start = std::size_t {0};

    while (true)
    {
        const auto end = path.find('/', start);
        const auto name = path.substr(start, end - start);

        if (name.empty() || name == "." || name == "..")
            return false;

        if (end == std::string::npos)
            return true;

        start = end + 1;
    }
}

std::optional<std::string> getFile(const Files& files, const std::string& path)
{
    const auto file = files.find(path);
    return file != files.end() ? std::optional {file->second} : std::nullopt;
}

void setFile(Files& files,
             const std::string& path,
             const std::optional<std::string>& text)
{
    if (text)
        files[path] = *text;
    else
        files.erase(path);
}
} // namespace

Files getStarterFiles()
{
    auto files = Files {};

    for (const auto& [path, data]: ResEmbed::getCategory("DirectoryDemoStarter"))
        files[path] = data.toString();

    return files;
}

std::string getFirstToEdit(const Files& files)
{
    for (const auto& [path, text]: files)
        if (text.find("EACP_RELOADABLE") != std::string::npos)
            return path;

    return files.empty() ? "" : files.begin()->first;
}

Project::Project(const Files& filesToEdit)
    : files(filesToEdit)
{
}

const Files& Project::getFiles() const
{
    return files;
}

bool Project::isUnsaved(const std::string& path) const
{
    const auto file = stored.find(path);
    return file == stored.end() || file->second != files.at(path);
}

bool Project::hasUnsaved() const
{
    return files != stored;
}

const Files& Project::getStored() const
{
    return stored;
}

Changes Project::getChanges() const
{
    auto changes = Changes {};

    for (const auto& [path, text]: stored)
        if (!files.contains(path))
            changes[path] = {};

    for (const auto& [path, text]: files)
        if (isUnsaved(path))
            changes[path] = text;

    return changes;
}

void Project::setStored(const Files& filesInStore)
{
    stored = filesInStore;
}

void Project::setStored(const Changes& changesInStore)
{
    for (const auto& [path, text]: changesInStore)
        setFile(stored, path, text);
}

eacp::Vector<std::string> Project::takeStored(const Files& filesInStore)
{
    auto newStored = Project {filesInStore};
    newStored.setStored(stored);

    auto conflicts = eacp::Vector<std::string> {};

    for (const auto& [path, text]: newStored.getChanges())
    {
        const auto mine = getFile(files, path);

        if (mine == getFile(stored, path))
            setFile(files, path, text);
        else if (mine != text)
            conflicts.push_back(path);
    }

    stored = filesInStore;
    return conflicts;
}

void Project::setText(const std::string& path, const std::string& text)
{
    files[path] = text;
}

std::string Project::add(const std::string& path)
{
    if (!isPathOfFile(path))
        return "Name a file inside the project";

    if (files.contains(path))
        return "There is a file with this name";

    for (const auto& [other, text]: files)
        if (other.starts_with(path + "/") || path.starts_with(other + "/"))
            return "A file and a folder have this name";

    files[path] = "";
    return {};
}

void Project::remove(const std::string& path)
{
    files.erase(path);
}
} // namespace WebDirectoryDemo
