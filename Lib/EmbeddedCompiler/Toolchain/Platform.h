#pragma once

#include <clang/Driver/Compilation.h>
#include <clang/Driver/Job.h>
#include <lld/Common/Driver.h>
#include <llvm/ADT/ArrayRef.h>
#include <llvm/ADT/SmallVector.h>
#include <llvm/ADT/StringRef.h>
#include <llvm/Option/ArgList.h>
#include <llvm/Support/StringSaver.h>
#include <llvm/TargetParser/Triple.h>

#include <string>

// What differs between the systems the app runs on. Each has a Platform-<system>.cpp
// that defines all of this.
namespace EmbeddedCompiler::Toolchain::Platform
{
using DefaultArguments = llvm::SmallVector<const char*, 16>;

inline constexpr auto systemToolchainOption =
    llvm::StringLiteral {"--system-toolchain"};

// The folder of the files that ship with the app.
std::string getDataDirectory(llvm::StringRef executable);

// clang options that go before the user's own. useShipped is false after
// --system-toolchain.
DefaultArguments getDefaultArguments(const llvm::opt::ArgList& userArguments,
                                     llvm::StringRef executable,
                                     bool useShipped,
                                     llvm::StringSaver& saver);

// Prints an error and returns true if the command needs libraries or headers that
// neither ship with the app nor were asked for or found on the machine.
bool reportMissingFiles(const clang::driver::Compilation& compilation,
                        llvm::StringRef executable,
                        llvm::StringRef programName);

// Whether clang, asked for the built-in lld, names it like this in a link job.
bool isBuiltInLinker(llvm::StringRef linker, llvm::StringRef executable);

bool canLinkFor(const llvm::Triple& target);

// Changes clang's planned link job into what lld needs on this machine.
void prepareLinkJob(clang::driver::Command& job,
                    const clang::driver::Compilation& compilation,
                    llvm::StringRef executable);

// Runs a tool in this process with a planned job's arguments and returns its exit
// code.
using BuiltInTool = int (*)(llvm::ArrayRef<const char*> arguments);

// What runs this job, which is neither a compile nor a link job, or null if only an
// external program could.
BuiltInTool findBuiltInTool(const clang::driver::Command& job);

// Whether the app can start itself to do a command again.
bool canStartProcesses();

// The name lld goes by,from which lldMain() picks one of the drivers.
const char* getLldName();
llvm::ArrayRef<lld::DriverDef> getLldDrivers();
} // namespace EmbeddedCompiler::Toolchain::Platform
