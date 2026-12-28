#include "Lld.h"

#include "Toolchain.h"

#include <lld/Common/Driver.h>
#include <lld/Common/ErrorHandler.h>
#include <llvm/ADT/SmallVector.h>
#include <llvm/Support/CrashRecoveryContext.h>
#include <llvm/Support/ManagedStatic.h>
#include <llvm/Support/Process.h>

#include <utility>

LLD_HAS_DRIVER(elf)

namespace EmbeddedCompiler::Toolchain
{
namespace
{
using LinkerArguments = llvm::SmallVector<const char*, 256>;

struct ExitHook
{
    ~ExitHook()
    {
        if (callback)
            callback();
    }

    std::function<void()> callback;
};

// lld skips atexit() handlers and destructors when it ends the process, but it
// does call llvm_shutdown(), which destroys this.
llvm::ManagedStatic<ExitHook> exitHook;

auto broken = false;

bool rejectFormat(llvm::ArrayRef<const char*>,
                  llvm::raw_ostream&,
                  llvm::raw_ostream& error,
                  bool,
                  bool)
{
    error << "ld.lld: error: only ELF output is supported\n";
    return false;
}

constexpr lld::DriverDef drivers[] = {{lld::Gnu, &lld::elf::link},
                                      {lld::MinGW, &rejectFormat},
                                      {lld::WinLink, &rejectFormat},
                                      {lld::Darwin, &rejectFormat},
                                      {lld::Wasm, &rejectFormat}};
} // namespace

int runLld(llvm::ArrayRef<const char*> arguments,
           llvm::raw_ostream& out,
           llvm::raw_ostream& error,
           std::function<void()> beforeExit)
{
    if (broken)
    {
        error << "error: skipped because an earlier link failed fatally\n";
        return 1;
    }

    // Lets lldMain() return after a fatal error on this thread.
    llvm::CrashRecoveryContext::Enable();

    auto all = LinkerArguments {"ld.lld"};
    all.append(arguments.begin(), arguments.end());

    exitHook->callback = std::move(beforeExit);
    auto result = lld::lldMain(all, out, error, drivers);
    exitHook->callback = {};

    broken = !result.canRunAgain;

    return result.retCode;
}

bool isLldBroken()
{
    return broken;
}

void exitIfLldIsBroken(int exitCode)
{
    if (!broken)
        return;

    llvm::outs().flush();
    lld::exitLld(exitCode);
}

std::string getLinkerCommandName()
{
    return "ld";
}

int runLinker(const std::vector<std::string>& arguments)
{
    if (llvm::sys::Process::FixupStandardFileDescriptors())
        return 1;

    auto linkerArguments = LinkerArguments {};

    for (const auto& argument: arguments)
        linkerArguments.push_back(argument.c_str());

    auto exitCode = runLld(linkerArguments, llvm::outs(), llvm::errs());
    exitIfLldIsBroken(exitCode);

    return exitCode;
}
} // namespace EmbeddedCompiler::Toolchain
