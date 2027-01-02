#include "StarterFolder.h"

#include <eacp/Core/Utils/Files.h>

#include <ResEmbed/ResEmbed.h>

#include <exception>
#include <filesystem>

namespace DirectoryDemo
{
using namespace eacp;

namespace
{
struct FolderContent
{
    bool isEmpty = true;

    // Why it is not known.
    std::string error;
};

std::string quoteName(const FilePath& path)
{
    return "\"" + path.fileName() + "\"";
}

// Hidden files do not count, for Finder adds one of its own.
FolderContent getContent(const FilePath& folder)
{
    auto content = FolderContent {};

    if (!Files::exists(folder))
        return content;

    if (!Files::isDirectory(folder))
    {
        content.error = quoteName(folder) + " is a file, not a folder";
        return content;
    }

    auto options = Files::DirectoryOptions {};
    options.onError = [&](const Files::TraversalError& error)
    {
        content.error = quoteName(folder) + " could not be read: " + error.message;
        return Files::Visit::stop;
    };

    Files::forEachEntry(folder,
                        options,
                        [&](const Files::DirectoryEntry&)
                        {
                            content.isEmpty = false;
                            return Files::Visit::stop;
                        });

    return content;
}

// Also the subfolders that are empty without them.
void removeWritten(const Vector<FilePath>& files, const FilePath& folder)
{
    for (const auto& file: files)
    {
        Files::removeFile(file);

        const auto parent = file.parentDirectory();
        auto ignored = std::error_code {};

        if (parent != folder)
            std::filesystem::remove(parent.str(), ignored);
    }
}
} // namespace

FilePath getStarterFolder()
{
    if (FilePath::appDataDirectory().empty())
        return {};

    return FilePath::appSupportDirectory("EmbeddedCompiler", "Directory Demo")
           / "My View";
}

std::string writeStarter(const FilePath& folder)
{
    if (folder.empty())
        return "There is no place for a new folder";

    const auto content = getContent(folder);

    if (!content.error.empty())
        return content.error;

    if (!content.isEmpty)
        return quoteName(folder) + " already has files. Choose another name";

    if (!Files::createDirectories(folder))
        return quoteName(folder) + " could not be made in "
               + folder.parentDirectory().str();

    auto written = Vector<FilePath> {};

    try
    {
        for (const auto& [name, data]: ResEmbed::getCategory("DirectoryDemoStarter"))
        {
            written.push_back(folder / name);
            Files::writeFile(written.back(), data.toStringView());
        }
    }
    catch (const std::exception& error)
    {
        removeWritten(written, folder);
        return quoteName(folder) + " could not be written: " + error.what();
    }

    return {};
}

FirstFolder getFirstFolder(const Vector<std::string>& commandLineArguments,
                           const FilePath& starterFolder)
{
    if (commandLineArguments.size() > 1)
        return {commandLineArguments[1], {}};

    const auto content = getContent(starterFolder);

    if (!content.isEmpty)
        return {starterFolder, {}};

    return {starterFolder, writeStarter(starterFolder)};
}
} // namespace DirectoryDemo
