#include "Platform.h"

#include <EmbeddedCompiler/CLibrary/CLibrary.h>

#include <clang/Driver/Driver.h>
#include <clang/Options/Options.h>
#include <llvm/ADT/STLExtras.h>
#include <llvm/ADT/SmallString.h>
#include <llvm/Support/Path.h>
#include <llvm/Support/raw_ostream.h>

#include <string>
#include <utility>

LLD_HAS_DRIVER(elf)

namespace EmbeddedCompiler::Toolchain::Platform
{
namespace
{
// Has the C library's headers and link-time files, but no runtime C library.
std::string getShippedSysroot(llvm::StringRef executable)
{
    auto path = llvm::SmallString<256> {getDataDirectory(executable)};
    llvm::sys::path::append(path, "sysroot");

    return std::string {path};
}

bool usesShippedSysroot(const clang::driver::Compilation& compilation,
                        llvm::StringRef executable)
{
    return compilation.getDriver().SysRoot == getShippedSysroot(executable);
}

bool asksForOther(const llvm::opt::ArgList& arguments,
                  llvm::opt::OptSpecifier option,
                  llvm::StringRef shipped)
{
    const auto* argument = arguments.getLastArg(option);

    return argument != nullptr && argument->getValue() != shipped;
}

// Asks for the runtime libraries beside the executable, except where that clashes
// with the user's own choice, which only another sysroot can satisfy:
//
// - libstdc++ unwinds with libgcc_s, which cannot share a stack with libunwind, so
//   it gets clang's usual libgcc for everything.
// - clang rejects libunwind together with libgcc.
DefaultArguments getRuntimeSelection(const llvm::opt::ArgList& userArguments)
{
    namespace options = clang::options;

    if (asksForOther(userArguments, options::OPT_stdlib_EQ, "libc++"))
        return {};

    if (asksForOther(userArguments, options::OPT_rtlib_EQ, "compiler-rt"))
        return {"-stdlib=libc++"};

    return {"-stdlib=libc++", "--rtlib=compiler-rt", "--unwindlib=libunwind"};
}

// clang compiles for position-independent executables by default, and most C++ code
// built that way cannot go into a shared library.
bool needsSharedLibraryCode(const llvm::opt::ArgList& userArguments)
{
    namespace options = clang::options;

    return userArguments.hasArg(options::OPT_shared)
           && !userArguments.hasArg(options::OPT_c, options::OPT_S, options::OPT_E)
           && !userArguments.hasArg(options::OPT_fPIC,
                                    options::OPT_fno_PIC,
                                    options::OPT_fpic,
                                    options::OPT_fno_pic,
                                    options::OPT_fPIE,
                                    options::OPT_fno_PIE,
                                    options::OPT_fpie,
                                    options::OPT_fno_pie);
}

bool isLinkJob(const clang::driver::Command& job)
{
    return job.getSource().getKind() == clang::driver::Action::LinkJobClass;
}

// The option that asks for something the shipped sysroot leaves out: GCC's
// libraries, or the static C library.
const llvm::opt::Arg*
    findUnshippedLibrary(const clang::driver::Compilation& compilation)
{
    namespace options = clang::options;

    const auto& arguments = compilation.getArgs();

    for (const auto option:
         {options::OPT_stdlib_EQ, options::OPT_rtlib_EQ, options::OPT_unwindlib_EQ})
    {
        const auto* argument = arguments.getLastArg(option);

        if (argument != nullptr
            && llvm::is_contained({"libstdc++", "libgcc"},
                                  llvm::StringRef {argument->getValue()}))
            return argument;
    }

    if (llvm::any_of(compilation.getJobs(), isLinkJob))
        return arguments.getLastArg(options::OPT_static, options::OPT_static_pie);

    return nullptr;
}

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

std::string getDataDirectory(llvm::StringRef executable)
{
    return std::string {llvm::sys::path::parent_path(executable)};
}

DefaultArguments getDefaultArguments(const llvm::opt::ArgList& userArguments,
                                     llvm::StringRef executable,
                                     bool useShipped,
                                     llvm::StringSaver& saver)
{
    auto defaults = DefaultArguments {};

    if (needsSharedLibraryCode(userArguments))
        defaults.push_back("-fPIC");

    if (useShipped)
    {
        defaults.push_back(
            saver.save("--sysroot=" + getShippedSysroot(executable)).data());
        defaults.append(getRuntimeSelection(userArguments));
    }

    return defaults;
}

bool reportMissingFiles(const clang::driver::Compilation& compilation,
                        llvm::StringRef executable,
                        llvm::StringRef programName)
{
    if (!usesShippedSysroot(compilation, executable))
        return false;

    const auto* option = findUnshippedLibrary(compilation);

    if (option == nullptr)
        return false;

    llvm::errs() << programName << ": error: '"
                 << option->getAsString(compilation.getArgs())
                 << "' needs libraries that do not ship with this compiler; add '"
                 << systemToolchainOption << "' to use the machine's own\n";

    return true;
}

bool isBuiltInLinker(llvm::StringRef linker, llvm::StringRef executable)
{
    return linker == executable;
}

bool canLinkFor(const llvm::Triple& target)
{
    return target.isOSBinFormatELF();
}

// Points the job at the C library this process runs with, whose link-time names the
// shipped sysroot does not have.
void prepareLinkJob(clang::driver::Command& job,
                    const clang::driver::Compilation& compilation,
                    llvm::StringRef executable)
{
    if (!usesShippedSysroot(compilation, executable))
        return;

    const auto library = findRunningCLibrary();
    auto arguments = llvm::opt::ArgStringList {};

    for (const auto* argument: job.getArguments())
        for (const auto& resolved: resolveLinkerArgument(library, argument))
            arguments.push_back(compilation.getArgs().MakeArgString(resolved));

    job.replaceArguments(std::move(arguments));
}

BuiltInTool findBuiltInTool(const clang::driver::Command&)
{
    return nullptr;
}

bool canStartProcesses()
{
    return true;
}

const char* getLldName()
{
    return "ld.lld";
}

llvm::ArrayRef<lld::DriverDef> getLldDrivers()
{
    return drivers;
}
} // namespace EmbeddedCompiler::Toolchain::Platform
