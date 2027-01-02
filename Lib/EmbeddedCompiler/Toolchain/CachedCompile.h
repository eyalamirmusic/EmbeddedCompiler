#pragma once

#include "CompileCache.h"

#include <llvm/ADT/SmallVector.h>

#include <optional>

namespace EmbeddedCompiler::Toolchain
{
enum class CachedCompile
{
    succeeded,
    failed,
    // Nothing was printed, and runCc1() has to do the job.
    notPossible,
    // The cache was at fault, or may have been. Nothing was printed, and the job has to
    // be done without the cache and in another process.
    crashed
};

// Compiles like runCc1(), but takes the object file from the cache if the same source
// was compiled before, and else at least what the source starts with.
CachedCompile runCc1WithCache(const llvm::SmallVectorImpl<const char*>& arguments,
                              const CompileCache& cache);
} // namespace EmbeddedCompiler::Toolchain
