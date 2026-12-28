#pragma once

#include <llvm/ADT/SmallVector.h>

namespace EmbeddedCompiler::Toolchain
{
// Matches clang::driver::Driver::CC1Main: the arguments start with the
// executable's name and "-cc1" or "-cc1as". Returns the exit code.
int runCc1(llvm::SmallVectorImpl<const char*>& arguments);
} // namespace EmbeddedCompiler::Toolchain
