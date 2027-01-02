#include "Platform.h"

#include <clang/Driver/Driver.h>
#include <clang/Driver/ToolChain.h>
#include <clang/Options/Options.h>
#include <llvm/ADT/STLExtras.h>
#include <llvm/ADT/SmallString.h>
#include <llvm/ADT/StringSwitch.h>
#include <llvm/Support/FileSystem.h>
#include <llvm/Support/Path.h>
#include <llvm/Support/Process.h>
#include <llvm/Support/raw_ostream.h>
#include <llvm/WindowsDriver/MSVCPaths.h>

#include <optional>
#include <string>

LLD_HAS_DRIVER(coff)

namespace EmbeddedCompiler::Toolchain::Platform
{
namespace
{
bool isLinkJob(const clang::driver::Command& job)
{
    return job.getSource().getKind() == clang::driver::Action::LinkJobClass;
}

std::optional<llvm::StringRef> getValue(const llvm::opt::ArgList& arguments,
                                        llvm::opt::OptSpecifier option)
{
    if (const auto* argument = arguments.getLastArg(option))
        return argument->getValue();

    return std::nullopt;
}

// The user's own choice of folders, from clang's -Xmicrosoft options.
struct ChosenFolders
{
    explicit ChosenFolders(const llvm::opt::ArgList& arguments)
        : tools(getValue(arguments, clang::options::OPT__SLASH_vctoolsdir))
        , toolsVersion(
              getValue(arguments, clang::options::OPT__SLASH_vctoolsversion))
        , sdk(getValue(arguments, clang::options::OPT__SLASH_winsdkdir))
        , sdkVersion(getValue(arguments, clang::options::OPT__SLASH_winsdkversion))
        , root(getValue(arguments, clang::options::OPT__SLASH_winsysroot))
    {
    }

    bool any() const { return tools || toolsVersion || sdk || sdkVersion || root; }

    std::optional<llvm::StringRef> tools;
    std::optional<llvm::StringRef> toolsVersion;
    std::optional<llvm::StringRef> sdk;
    std::optional<llvm::StringRef> sdkVersion;
    std::optional<llvm::StringRef> root;
};

bool hasSdkHeaders(const std::string& sdk,
                   const std::string& version,
                   llvm::StringRef part)
{
    auto path = llvm::SmallString<256> {sdk};
    llvm::sys::path::append(path, "Include", version, part);

    return llvm::sys::fs::is_directory(path);
}

// Looks in the same places as clang, in the same order.
bool hasVisualStudio(llvm::vfs::FileSystem& files,
                     const ChosenFolders& chosen,
                     const llvm::Triple& target)
{
    auto path = std::string {};
    auto layout = llvm::ToolsetLayout::OlderVS;

    const auto found =
        llvm::findVCToolChainViaCommandLine(
            files, chosen.tools, chosen.toolsVersion, chosen.root, path, layout)
        || llvm::findVCToolChainViaEnvironment(files, path, layout)
        || llvm::findVCToolChainViaSetupConfig(
            files, chosen.toolsVersion, path, layout)
        || llvm::findVCToolChainViaRegistry(path, layout);

    return found
           && llvm::sys::fs::is_directory(llvm::getSubDirectoryPath(
               llvm::SubDirectoryType::Include, layout, path, target.getArch()));
}

bool hasWindowsSdk(llvm::vfs::FileSystem& files, const ChosenFolders& chosen)
{
    auto path = std::string {};
    auto major = 0;
    auto includeVersion = std::string {};
    auto libraryVersion = std::string {};

    if (!llvm::getWindowsSDKDir(files,
                                chosen.sdk,
                                chosen.sdkVersion,
                                chosen.root,
                                path,
                                major,
                                includeVersion,
                                libraryVersion)
        || !hasSdkHeaders(path, includeVersion, "um"))
        return false;

    auto runtimePath = std::string {};
    auto runtimeVersion = std::string {};

    return llvm::getUniversalCRTSdkDir(files,
                                       chosen.sdk,
                                       chosen.sdkVersion,
                                       chosen.root,
                                       runtimePath,
                                       runtimeVersion)
           && hasSdkHeaders(runtimePath, runtimeVersion, "ucrt");
}

bool isSetInEnvironment(llvm::StringRef name)
{
    const auto value = llvm::sys::Process::GetEnv(name);

    return value && !value->empty();
}

// Whether clang takes all folders from the variables that a Visual Studio command
// prompt sets, and so looks for none itself.
bool usesEnvironment(const clang::driver::Compilation& compilation,
                     const ChosenFolders& chosen)
{
    return !chosen.any() && isSetInEnvironment("INCLUDE")
           && (llvm::none_of(compilation.getJobs(), isLinkJob)
               || isSetInEnvironment("LIB"));
}

// Links the C runtime that -fms-runtime-lib asks for.
const char* getRuntimeArgument(const llvm::opt::ArgList& arguments)
{
    const auto runtime =
        arguments.getLastArgValue(clang::options::OPT_fms_runtime_lib_EQ);

    return llvm::StringSwitch<const char*>(runtime)
        .Case("dll", "-defaultlib:msvcrt")
        .Case("dll_dbg", "-defaultlib:msvcrtd")
        .Case("static_dbg", "-defaultlib:libcmtd")
        .Default("-defaultlib:libcmt");
}

constexpr lld::DriverDef drivers[] = {{lld::WinLink, &lld::coff::link}};
} // namespace

std::string getDataDirectory(llvm::StringRef executable)
{
    return std::string {llvm::sys::path::parent_path(executable)};
}

// clang itself looks for the machine's Visual Studio and Windows SDK, so
// --system-toolchain changes nothing. The C runtime is the DLL that the app uses, so
// that the app and a library it loads share a heap.
DefaultArguments getDefaultArguments(const llvm::opt::ArgList&,
                                     llvm::StringRef,
                                     bool,
                                     llvm::StringSaver&)
{
    return {"-fms-runtime-lib=dll"};
}

bool reportMissingFiles(const clang::driver::Compilation& compilation,
                        llvm::StringRef,
                        llvm::StringRef programName)
{
    const auto& target = compilation.getDefaultToolChain().getTriple();
    const auto chosen = ChosenFolders {compilation.getArgs()};

    if (compilation.getJobs().empty() || !target.isWindowsMSVCEnvironment()
        || usesEnvironment(compilation, chosen))
        return false;

    auto& files = compilation.getDriver().getVFS();
    const char* missing = nullptr;

    if (!hasVisualStudio(files, chosen, target))
        missing = "Visual Studio C++ tools";
    else if (!hasWindowsSdk(files, chosen))
        missing = "Windows SDK";

    if (missing == nullptr)
        return false;

    llvm::errs() << programName << ": error: no " << missing
                 << " found; install Visual Studio Build Tools with the workload "
                    "'Desktop development with C++' and a Windows SDK\n";

    return true;
}

// For MSVC's targets clang ignores --ld-path, and names the lld-link.exe that it
// finds on the PATH, or just "lld-link".
bool isBuiltInLinker(llvm::StringRef linker, llvm::StringRef executable)
{
    return linker == executable
           || llvm::sys::path::stem(linker).equals_insensitive(getLldName());
}

bool canLinkFor(const llvm::Triple& target)
{
    return target.isWindowsMSVCEnvironment() && target.isOSBinFormatCOFF();
}

// Names this executable as the linker, and corrects the C runtime: clang plans for
// the static one whatever -fms-runtime-lib says.
void prepareLinkJob(clang::driver::Command& job,
                    const clang::driver::Compilation& compilation,
                    llvm::StringRef executable)
{
    if (!isBuiltInLinker(job.getExecutable(), executable))
        return;

    const auto& userArguments = compilation.getArgs();
    job.replaceExecutable(userArguments.MakeArgString(executable));

    auto arguments = job.getArguments();
    auto runtime = llvm::find_if(
        arguments,
        [](const char* argument)
        { return llvm::StringRef {argument} == "-defaultlib:libcmt"; });

    if (runtime == arguments.end())
        return;

    *runtime = getRuntimeArgument(userArguments);
    job.replaceArguments(arguments);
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
    return "lld-link";
}

llvm::ArrayRef<lld::DriverDef> getLldDrivers()
{
    return drivers;
}
} // namespace EmbeddedCompiler::Toolchain::Platform
