#pragma once

#include <eacp/Core/Process/Process.h>
#include <eacp/Core/Utils/FilePath.h>

namespace EmbeddedCompiler
{
// Only the user can open it. A failure shows when the folder is used.
void createPrivateFolder(const eacp::FilePath& folder);

// Runs the process in the folder and has it put its temporary files there.
void runInside(const eacp::FilePath& folder, eacp::Processes::ProcessOptions& options);

// Has the c++ command keep its results in the folder, unless the path is empty. An
// option of the same name after it wins.
void addCompileCache(const eacp::FilePath& folder,
                     eacp::Processes::ProcessOptions& options);
} // namespace EmbeddedCompiler
