#pragma once

#include "CompileCache.h"
#include "CompileJob.h"

#include <optional>

namespace EmbeddedCompiler::Toolchain
{
// Takes the #includes that the source starts with from a precompiled header in the
// cache, and puts one there if it has none. Returns nothing if that is not possible for
// this job or changes its messages. Nothing was printed then or after a crash, and the
// job has to be done without.
std::optional<CompileResult>
    compileWithPrecompiledIncludes(const CompileJob& job, const CompileCache& cache);
} // namespace EmbeddedCompiler::Toolchain
