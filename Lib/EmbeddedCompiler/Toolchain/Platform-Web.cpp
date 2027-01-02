#include "Platform.h"

#include <clang/Driver/Tool.h>
#include <clang/Driver/ToolChain.h>
#include <llvm/ADT/STLExtras.h>
#include <llvm/ADT/SmallString.h>
#include <llvm/Support/Path.h>

#include <string>
#include <utility>

LLD_HAS_DRIVER(wasm)

namespace EmbeddedCompiler::Toolchain::Platform
{
namespace
{
constexpr lld::DriverDef drivers[] = {{lld::Wasm, &lld::wasm::link}};

std::string getShippedSysroot(llvm::StringRef executable)
{
    auto path = llvm::SmallString<256> {getDataDirectory(executable)};
    llvm::sys::path::append(path, "sysroot");

    return std::string {path};
}
} // namespace

std::string getDataDirectory(llvm::StringRef executable)
{
    return std::string {llvm::sys::path::parent_path(executable)};
}

// There is no machine whose own toolchain could be used, so --system-toolchain changes
// nothing.
//
// - Programs are for WASI: Emscripten's need JavaScript that only its own tools make.
// - The shipped libraries throw with the standard's instructions, and clang's own default
//   is still the older ones. An engine takes only modules that keep to one of the two.
// - clang would run wasm-opt after linking, if it found one.
// - The page's console is no terminal, but Emscripten says that it is.
DefaultArguments getDefaultArguments(const llvm::opt::ArgList&,
                                     llvm::StringRef executable,
                                     bool,
                                     llvm::StringSaver& saver)
{
    return {"--target=wasm32-wasip1",
            saver.save("--sysroot=" + getShippedSysroot(executable)).data(),
            "-fwasm-exceptions",
            "-mllvm",
            "-wasm-use-legacy-eh=false",
            "--no-wasm-opt",
            "-fno-color-diagnostics"};
}

bool reportMissingFiles(const clang::driver::Compilation&,
                        llvm::StringRef,
                        llvm::StringRef)
{
    return false;
}

// For WebAssembly, clang ignores --ld-path and names its default linker.
bool isBuiltInLinker(llvm::StringRef linker, llvm::StringRef)
{
    return linker == getLldName();
}

bool canLinkFor(const llvm::Triple& target)
{
    return target.isOSBinFormatWasm();
}

void prepareLinkJob(clang::driver::Command& job,
                    const clang::driver::Compilation&,
                    llvm::StringRef)
{
    if (!job.getCreator().getToolChain().getTriple().isOSWASI())
        return;

    auto arguments = job.getArguments();

    // Exceptions need libunwind, which clang leaves to the user.
    const auto isCxxAbi = [](const char* argument)
    { return llvm::StringRef {argument} == "-lc++abi"; };

    if (llvm::any_of(arguments, isCxxAbi))
        arguments.push_back("-lunwind");

    // lld's default is 64 KB, which a few local arrays exceed. This is what Linux and
    // macOS give a program. It goes first, so that the user's own size wins.
    arguments.insert(arguments.begin(), {"-z", "stack-size=8388608"});

    job.replaceArguments(std::move(arguments));
}

BuiltInTool findBuiltInTool(const clang::driver::Command&)
{
    return nullptr;
}

bool canStartProcesses()
{
    return false;
}

const char* getLldName()
{
    return "wasm-ld";
}

llvm::ArrayRef<lld::DriverDef> getLldDrivers()
{
    return drivers;
}
} // namespace EmbeddedCompiler::Toolchain::Platform
