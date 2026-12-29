#pragma once

#include <eacp/Core/Process/Process.h>
#include <eacp/Core/Utils/FilePath.h>

namespace EmbeddedCompiler
{
// Only the user can open it. A failure shows when the folder is used.
void createPrivateFolder(const eacp::FilePath& folder);

// Runs the process in the folder and has it put its temporary files there.
void runInside(const eacp::FilePath& folder, eacp::Processes::ProcessOptions& options);
} // namespace EmbeddedCompiler
