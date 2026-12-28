#include "AppleSdk.h"

#include <cstdlib>
#include <filesystem>
#include <system_error>

namespace EmbeddedCompiler::Toolchain
{
namespace
{
using Path = std::filesystem::path;

bool isPresent(const Path& path)
{
    auto error = std::error_code {};
    return std::filesystem::exists(path, error);
}

Path getEnvironmentPath(const char* name)
{
    const auto* value = std::getenv(name);
    return value != nullptr ? Path {value} : Path {};
}

// What xcode-select --switch chose. macOS 27 has the first link, and older versions
// only the second.
Path getSelectedDeveloperDirectory()
{
    if (auto directory = getEnvironmentPath("DEVELOPER_DIR"); !directory.empty())
        return directory;

    for (const auto* link:
         {"/var/select/developer_dir", "/var/db/xcode_select_link"})
    {
        auto error = std::error_code {};
        auto directory = std::filesystem::read_symlink(link, error);

        if (!error)
            return directory;
    }

    return {};
}

std::optional<std::string> findSdkIn(const Path& developerDirectory)
{
    constexpr auto* commandLineTools = "SDKs/MacOSX.sdk";
    constexpr auto* xcode = "Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk";
    constexpr auto* xcodeBundle =
        "Contents/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk";

    for (const auto* location: {commandLineTools, xcode, xcodeBundle})
        if (auto sdk = developerDirectory / location; isPresent(sdk))
            return sdk.string();

    return std::nullopt;
}
} // namespace

bool isSdkRootUsable()
{
    const auto path = getEnvironmentPath("SDKROOT");

    return path.is_absolute() && path != "/" && isPresent(path);
}

std::optional<std::string> findMacOSSdk()
{
    for (const auto& directory: {getSelectedDeveloperDirectory(),
                                 Path {"/Library/Developer/CommandLineTools"},
                                 Path {"/Applications/Xcode.app"}})
        if (directory.is_absolute())
            if (auto sdk = findSdkIn(directory))
                return sdk;

    return std::nullopt;
}
} // namespace EmbeddedCompiler::Toolchain
