#pragma once

#include <eacp/Core/Utils/FilePath.h>

namespace EmbeddedCompiler
{
// Where all of the user's builds share their results, inside the system's folder for
// such files. Empty when that is unknown.
eacp::FilePath getDefaultCacheDirectory();
} // namespace EmbeddedCompiler
