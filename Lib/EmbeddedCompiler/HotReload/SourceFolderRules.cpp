#include "SourceFolderRules.h"

namespace EmbeddedCompiler
{
std::string getSourceFolderError(const SourceFolderCounts& counts)
{
    if (counts.files > maxSourceFolderFiles)
        return "The folder has more than " + std::to_string(maxSourceFolderFiles)
               + " C++ files";

    if (counts.entries > maxSourceFolderEntries)
        return "The folder has more than " + std::to_string(maxSourceFolderEntries)
               + " files and folders";

    if (counts.sources == 0)
        return "The folder has no .cpp, .cc or .cxx files";

    return {};
}
} // namespace EmbeddedCompiler
