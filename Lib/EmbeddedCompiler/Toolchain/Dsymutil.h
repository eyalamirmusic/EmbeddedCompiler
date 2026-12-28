#pragma once

#include <llvm/ADT/ArrayRef.h>

namespace EmbeddedCompiler::Toolchain
{
// Runs LLVM's dsymutil in this process and returns its exit code. The arguments
// exclude the tool's own name. Files with several architectures and --codesign are
// not supported: dsymutil starts other programs for them.
int runDsymutil(llvm::ArrayRef<const char*> arguments);
} // namespace EmbeddedCompiler::Toolchain
