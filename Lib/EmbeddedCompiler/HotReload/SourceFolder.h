#pragma once

#include "ReloadablePlugin.h"
#include "SourceFolderRules.h"

#include <string>

namespace EmbeddedCompiler
{
// The C++ files below a folder, as they were when it was scanned. Two scans are equal
// when they found the same files, whatever is in these.
struct SourceFolder
{
    bool operator==(const SourceFolder& other) const = default;

    eacp::FilePath path;

    // All absolute, and always in the same order.
    eacp::Vector<eacp::FilePath> sources;
    eacp::Vector<eacp::FilePath> headers;

    // Why the folder cannot be compiled, for people. Empty when it can be.
    std::string error;
};

// Leaves out hidden files and folders, what CMake builds or configures in, and folders
// that are symbolic links. What cannot be read below the folder is skipped. Never throws
// for what is on the disk.
[[nodiscard]] SourceFolder scanSourceFolder(const eacp::FilePath& folder);

// The settings with all sources of the folder added to what they compile, and the folder
// to where headers are found. Only the folder's files are watched. The folder must have
// no error.
[[nodiscard]] PluginSettings addSourceFolder(PluginSettings settings,
                                             const SourceFolder& folder);
} // namespace EmbeddedCompiler
