#include "SourceFolder.h"

#include <eacp/Core/Utils/Files.h>

namespace EmbeddedCompiler
{
using namespace eacp;

namespace
{
bool isBuildFolder(const FilePath& folder)
{
    return folder.fileName() == cmakeFilesFolder
           || Files::exists(folder / cmakeCacheFile);
}

void setError(SourceFolder& folder, const std::string& error)
{
    folder.sources.clear();
    folder.headers.clear();
    folder.error = error;
}
} // namespace

SourceFolder scanSourceFolder(const FilePath& folder)
{
    auto result = SourceFolder {};
    result.path = Files::absolute(folder);

    auto readError = std::string {};
    auto counts = SourceFolderCounts {};

    auto options = Files::DirectoryOptions {};
    options.recursive = true;
    options.onError = [&](const Files::TraversalError& error)
    {
        if (error.path == result.path)
            readError = error.message;

        return Files::Visit::next;
    };

    const auto visit = [&](const Files::DirectoryEntry& entry)
    {
        if (++counts.entries > maxSourceFolderEntries)
            return Files::Visit::stop;

        if (entry.kind == Files::EntryKind::directory)
            return isBuildFolder(entry.path) ? Files::Visit::skipChildren
                                             : Files::Visit::next;

        const auto isSource = entry.path.hasExtension(sourceExtensions);

        if (!isSource && !entry.path.hasExtension(headerExtensions))
            return Files::Visit::next;

        // Also true for a link to a file.
        if (!Files::isFile(entry.path))
            return Files::Visit::next;

        if (++counts.files > maxSourceFolderFiles)
            return Files::Visit::stop;

        counts.sources += isSource ? 1 : 0;
        (isSource ? result.sources : result.headers).push_back(entry.path);
        return Files::Visit::next;
    };

    const auto wasRead = Files::forEachEntry(result.path, options, visit);

    const auto error = !wasRead || !readError.empty()
                           ? "The folder could not be read: " + readError
                           : getSourceFolderError(counts);

    if (!error.empty())
        setError(result, error);

    return result;
}

PluginSettings addSourceFolder(PluginSettings settings, const SourceFolder& folder)
{
    settings.arguments.push_back("-I" + folder.path.str());

    for (const auto& source: folder.sources)
        settings.arguments.push_back(source.str());

    settings.watchedFiles = folder.sources;

    for (const auto& header: folder.headers)
        settings.watchedFiles.push_back(header);

    return settings;
}
} // namespace EmbeddedCompiler
