#include "Platform.h"

#include "AppleSdk.h"
#include "Dsymutil.h"

#include <clang/Driver/Tool.h>
#include <clang/Options/Options.h>
#include <llvm/ADT/SmallString.h>
#include <llvm/Support/Path.h>
#include <llvm/Support/raw_ostream.h>

LLD_HAS_DRIVER(macho)

namespace EmbeddedCompiler::Toolchain::Platform
{
namespace
{
bool targetsMacOS(const llvm::opt::ArgList& arguments)
{
    const auto* target = arguments.getLastArg(clang::options::OPT_target);

    return target == nullptr || llvm::Triple {target->getValue()}.isMacOSX();
}

// Whether clang would look for the macOS SDK's files in the root directory, where
// there are none.
bool needsSdk(const llvm::opt::ArgList& arguments)
{
    namespace options = clang::options;

    return targetsMacOS(arguments)
           && !arguments.hasArg(options::OPT_isysroot, options::OPT__sysroot_EQ)
           && !isSdkRootUsable();
}

constexpr lld::DriverDef drivers[] = {{lld::Darwin, &lld::macho::link}};
} // namespace

// Contents/Resources of the bundle, whose executable is in Contents/MacOS.
std::string getDataDirectory(llvm::StringRef executable)
{
    namespace path = llvm::sys::path;

    auto directory =
        llvm::SmallString<256> {path::parent_path(path::parent_path(executable))};
    path::append(directory, "Resources");

    return std::string {directory};
}

// The SDK is always the machine's, so --system-toolchain changes nothing.
DefaultArguments getDefaultArguments(const llvm::opt::ArgList& userArguments,
                                     llvm::StringRef,
                                     bool,
                                     llvm::StringSaver& saver)
{
    if (!needsSdk(userArguments))
        return {};

    if (const auto sdk = findMacOSSdk())
        return {"-isysroot", saver.save(*sdk).data()};

    return {};
}

bool reportMissingFiles(const clang::driver::Compilation& compilation,
                        llvm::StringRef,
                        llvm::StringRef programName)
{
    if (compilation.getJobs().empty() || !needsSdk(compilation.getArgs()))
        return false;

    llvm::errs()
        << programName
        << ": error: no macOS SDK found; install Apple's Command Line Tools "
           "with 'xcode-select --install'\n";

    return true;
}

bool isBuiltInLinker(llvm::StringRef linker, llvm::StringRef executable)
{
    return linker == executable;
}

bool canLinkFor(const llvm::Triple& target)
{
    return target.isMacOSX() && target.isOSBinFormatMachO();
}

// clang plans the job for lld as it is.
void prepareLinkJob(clang::driver::Command&,
                    const clang::driver::Compilation&,
                    llvm::StringRef)
{
}

BuiltInTool findBuiltInTool(const clang::driver::Command& job)
{
    if (job.getCreator().isDsymutilJob())
        return &runDsymutil;

    return nullptr;
}

bool canStartProcesses()
{
    return true;
}

const char* getLldName()
{
    return "ld64.lld";
}

llvm::ArrayRef<lld::DriverDef> getLldDrivers()
{
    return drivers;
}
} // namespace EmbeddedCompiler::Toolchain::Platform
