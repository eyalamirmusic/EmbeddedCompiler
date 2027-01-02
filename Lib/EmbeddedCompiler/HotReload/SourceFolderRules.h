#pragma once

#include <string>

// Which files and folders below a source folder count. SourceFolder.cpp follows these on
// the disk, and Apps/WebDirectoryDemo in a browser.
namespace EmbeddedCompiler
{
// More C++ files than this are an error.
constexpr auto maxSourceFolderFiles = 500;

// So are more files and folders of any kind, for a home folder can have few C++ files
// and take minutes to search.
constexpr auto maxSourceFolderEntries = 50'000;

constexpr auto sourceExtensions = "cpp;cc;cxx";
constexpr auto headerExtensions = "h;hh;hpp;hxx;inl;ipp";

// CMakeFiles has sources of CMake's own, and is beside the user's when a project is
// configured in its source folder. A folder with the other one is where CMake builds.
constexpr auto cmakeFilesFolder = "CMakeFiles";
constexpr auto cmakeCacheFile = "CMakeCache.txt";

struct SourceFolderCounts
{
    // Sources and headers.
    int files = 0;
    int sources = 0;

    // Files and folders of any kind.
    int entries = 0;
};

// Why a folder with these cannot be compiled, for people. Empty when it can be.
[[nodiscard]] std::string getSourceFolderError(const SourceFolderCounts& counts);
} // namespace EmbeddedCompiler
