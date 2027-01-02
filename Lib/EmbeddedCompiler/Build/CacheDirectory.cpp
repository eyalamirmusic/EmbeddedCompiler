#include "CacheDirectory.h"

namespace EmbeddedCompiler
{
using namespace eacp;

FilePath getDefaultCacheDirectory()
{
    const auto directory =
        FilePath::appCacheDirectory("EmbeddedCompiler", "CompileCache");

    // Relative when the user's home folder is unknown.
    return directory.isAbsolute() ? directory : FilePath {};
}
} // namespace EmbeddedCompiler
