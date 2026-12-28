#pragma once

#include <llvm/ADT/ArrayRef.h>
#include <llvm/Support/raw_ostream.h>

#include <functional>

namespace EmbeddedCompiler::Toolchain
{
// Runs the platform's lld driver in this process and returns its exit code. The arguments
// exclude the linker's own name. Refuses to run once isLldBroken().
//
// A fatal error on one of lld's worker threads ends the process with _exit():
// beforeExit is then called on that thread.
int runLld(llvm::ArrayRef<const char*> arguments,
           llvm::raw_ostream& out,
           llvm::raw_ostream& error,
           std::function<void()> beforeExit = {});

// True after a fatal error or a crash in lld, which leaves its global state
// undefined.
bool isLldBroken();

// Ends the process if isLldBroken(), because a normal exit could then crash.
void exitIfLldIsBroken(int exitCode);
} // namespace EmbeddedCompiler::Toolchain
