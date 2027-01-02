#include "PrivateFolder.h"

#include <eacp/Core/Utils/Files.h>
#include <eacp/Core/Utils/StdPath.h>

#include <filesystem>
#include <system_error>

namespace EmbeddedCompiler
{
using namespace eacp;

void createPrivateFolder(const FilePath& folder)
{
    Files::createDirectories(folder);

    auto ignored = std::error_code {};
    std::filesystem::permissions(
        toStdPath(folder), std::filesystem::perms::owner_all, ignored);
}

void runInside(const FilePath& folder, Processes::ProcessOptions& options)
{
    options.workingDirectory = folder.str();

    for (const auto* name: {"TMPDIR", "TMP", "TEMP"})
        options.environment.push_back({name, folder.str()});
}

void addCompileCache(const FilePath& folder, Processes::ProcessOptions& options)
{
    if (!folder.empty())
        options.arguments.push_back("--compile-cache="
                                    + Files::absolute(folder).str());
}
} // namespace EmbeddedCompiler
