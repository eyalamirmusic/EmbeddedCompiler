#pragma once

#include <eacp/Core/Utils/Common.h>
#include <eacp/Core/Utils/FilePath.h>

#include <string>

namespace DirectoryDemo
{
// A folder to open, and why it could not be made, for people. The error is empty when
// the folder is there, or was not to be made.
struct FirstFolder
{
    eacp::FilePath path;
    std::string error;
};

// Where the app keeps the folder that it opens when none is named. Empty when the system
// has no place for an app's data.
[[nodiscard]] eacp::FilePath getStarterFolder();

// Makes the folder and writes the files of Sample there. Refuses a folder that has
// anything but hidden files, so that no file is ever replaced. Returns why it failed, for
// people, or an empty text. Leaves none of its files behind when it fails.
[[nodiscard]] std::string writeStarter(const eacp::FilePath& folder);

// The folder that the arguments name, which is not written to. Without one, the starter
// folder: as the user left it, or written when it is missing or empty.
[[nodiscard]] FirstFolder
    getFirstFolder(const eacp::Vector<std::string>& commandLineArguments,
                   const eacp::FilePath& starterFolder);
} // namespace DirectoryDemo
