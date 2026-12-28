#include "Toolchain.h"

#include "Cc1.h"
#include "Lld.h"

#include <EmbeddedCompiler/CLibrary/CLibrary.h>

#include <clang/Basic/Diagnostic.h>
#include <clang/Basic/DiagnosticIDs.h>
#include <clang/Basic/DiagnosticOptions.h>
#include <clang/Basic/Stack.h>
#include <clang/Basic/Version.h>
#include <clang/Driver/Compilation.h>
#include <clang/Driver/Driver.h>
#include <clang/Driver/Tool.h>
#include <clang/Driver/ToolChain.h>
#include <clang/Frontend/CompilerInvocation.h>
#include <clang/Frontend/TextDiagnosticPrinter.h>
#include <clang/Options/Options.h>
#include <llvm/Support/Allocator.h>
#include <llvm/Support/BuryPointer.h>
#include <llvm/Support/CrashRecoveryContext.h>
#include <llvm/Support/FileSystem.h>
#include <llvm/Support/Path.h>
#include <llvm/Support/Process.h>
#include <llvm/Support/StringSaver.h>
#include <llvm/Support/TargetSelect.h>
#include <llvm/Support/Timer.h>
#include <llvm/Support/VirtualFileSystem.h>
#include <llvm/Support/raw_ostream.h>
#include <llvm/TargetParser/Host.h>

#include <algorithm>
#include <cstdlib>
#include <memory>
#include <optional>
#include <utility>

namespace EmbeddedCompiler::Toolchain
{
namespace
{
using ClangArguments = llvm::SmallVector<const char*, 256>;
using DefaultArguments = llvm::SmallVector<const char*, 16>;
using FailingCommands =
    llvm::SmallVector<std::pair<int, const clang::driver::Command*>, 4>;

constexpr auto systemToolchainOption = llvm::StringLiteral {"--system-toolchain"};

std::string getExecutablePath()
{
    return llvm::sys::fs::getMainExecutable(
        nullptr, reinterpret_cast<void*>(&getExecutablePath));
}

std::string getLibraryDirectory(llvm::StringRef executable)
{
    auto path = llvm::SmallString<256> {llvm::sys::path::parent_path(executable)};
    llvm::sys::path::append(path, "lib");

    return std::string {path};
}

std::string getResourceDirectory(llvm::StringRef executable)
{
    auto path = llvm::SmallString<256> {getLibraryDirectory(executable)};
    llvm::sys::path::append(path, "clang", CLANG_VERSION_MAJOR_STRING);

    return std::string {path};
}

// Has the C library's headers and link-time files, but no runtime C library.
std::string getShippedSysroot(llvm::StringRef executable)
{
    auto path = llvm::SmallString<256> {llvm::sys::path::parent_path(executable)};
    llvm::sys::path::append(path, "sysroot");

    return std::string {path};
}

const char* getDriverMode(Language language)
{
    return language == Language::cxx ? "--driver-mode=g++" : "--driver-mode=gcc";
}

// Printing a crash's stack trace otherwise runs llvm-symbolizer from the PATH.
void disableExternalSymbolizer()
{
#if LLVM_ON_UNIX
    ::setenv("LLVM_DISABLE_SYMBOLIZATION", "1", 1);
#endif
}

bool isCc1Job(const clang::driver::Command& job)
{
    const auto& arguments = job.getArguments();

    return !arguments.empty()
           && llvm::StringRef {arguments.front()}.starts_with("-cc1");
}

bool onlyPrintsJobs(const clang::driver::Compilation& compilation)
{
    namespace options = clang::options;

    return compilation.getArgs().hasArg(options::OPT__HASH_HASH_HASH,
                                        options::OPT_fdriver_only);
}

bool isLinkJob(const clang::driver::Command& job)
{
    return job.getSource().getKind() == clang::driver::Action::LinkJobClass;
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

// Removes our own option, which clang does not know. Whatever follows "--" is an
// input file.
bool takeSystemToolchainOption(ClangArguments& arguments)
{
    auto isOption = [](const char* argument)
    { return llvm::StringRef {argument} == systemToolchainOption; };

    auto* end = llvm::find_if(arguments,
                              [](const char* argument)
                              { return llvm::StringRef {argument} == "--"; });
    auto* removed = std::remove_if(arguments.begin(), end, isOption);
    auto found = removed != end;
    arguments.erase(removed, end);

    return found;
}

// Makes the driver plan for lld, name this executable as the linker without
// looking for one on the machine, and use the shipped sysroot and runtime
// libraries. These go before the user's own arguments, so that the user's win.
void addDefaults(ClangArguments& arguments,
                 const std::string& executable,
                 llvm::StringSaver& saver)
{
    const auto useShipped = !takeSystemToolchainOption(arguments);

    auto missingIndex = 0u;
    auto missingCount = 0u;
    const auto userArguments = clang::getDriverOptTable().ParseArgs(
        llvm::ArrayRef<const char*> {arguments}.drop_front(),
        missingIndex,
        missingCount,
        llvm::opt::Visibility {clang::options::ClangOption});

    auto defaults =
        DefaultArguments {"--start-no-unused-arguments",
                          "-fuse-ld=lld",
                          saver.save("--ld-path=" + executable).data()};

    if (needsSharedLibraryCode(userArguments))
        defaults.push_back("-fPIC");

    if (useShipped)
    {
        defaults.push_back(
            saver.save("--sysroot=" + getShippedSysroot(executable)).data());
        defaults.append(getRuntimeSelection(userArguments));
    }

    defaults.push_back("--end-no-unused-arguments");

    arguments.insert(arguments.begin() + 1, defaults.begin(), defaults.end());
}

bool usesShippedSysroot(const clang::driver::Compilation& compilation,
                        llvm::StringRef executable)
{
    return compilation.getDriver().SysRoot == getShippedSysroot(executable);
}

// The option that asks for something the shipped sysroot leaves out: GCC's
// libraries, or the static C library.
const llvm::opt::Arg*
    findUnshippedLibrary(const clang::driver::Compilation& compilation)
{
    namespace options = clang::options;

    const auto& arguments = compilation.getArgs();

    for (const auto option: {options::OPT_stdlib_EQ,
                             options::OPT_rtlib_EQ,
                             options::OPT_unwindlib_EQ})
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

bool reportUnshippedLibrary(const clang::driver::Compilation& compilation,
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

// The option, from the command line or a configuration file, that asks for
// another linker than addDefaults() did.
const llvm::opt::Arg* findOtherLinker(const llvm::opt::ArgList& arguments,
                                      llvm::StringRef executable)
{
    namespace options = clang::options;

    const auto* path = arguments.getLastArg(options::OPT_ld_path_EQ);

    if (path != nullptr && path->getValue() != executable)
        return path;

    const auto* name = arguments.getLastArg(options::OPT_fuse_ld_EQ);

    if (name != nullptr && name->getValue() != llvm::StringRef {"lld"})
        return name;

    return nullptr;
}

bool reportOtherLinker(const clang::driver::Compilation& compilation,
                       llvm::StringRef executable,
                       llvm::StringRef programName)
{
    if (llvm::none_of(compilation.getJobs(), isLinkJob))
        return false;

    const auto& arguments = compilation.getArgs();
    const auto* option = findOtherLinker(arguments, executable);

    if (option == nullptr)
        return false;

    llvm::errs() << programName << ": error: '" << option->getAsString(arguments)
                 << "' is not supported: the built-in lld is the only linker\n";

    return true;
}

bool reportUnsupportedJobs(const clang::driver::JobList& jobs,
                           llvm::StringRef executable,
                           llvm::StringRef programName)
{
    for (const auto& job: jobs)
    {
        if (isCc1Job(job))
            continue;

        const auto linksHere = isLinkJob(job) && job.getExecutable() == executable;
        const auto& target = job.getCreator().getToolChain().getTriple();

        if (linksHere && target.isOSBinFormatELF())
            continue;

        llvm::errs() << programName << ": error: ";

        if (linksHere)
            llvm::errs() << "linking for '" << target.str()
                         << "' is not supported\n";
        else
            llvm::errs() << "this command needs the external program '"
                         << job.getExecutable() << "', which is not supported\n";

        return true;
    }

    return false;
}

// Runs a planned link job in this process. The subcommand's name comes first in
// the arguments, so that the printed command can be run.
class LldCommand final : public clang::driver::Command
{
public:
    LldCommand(const Command& job,
               const char* subcommand,
               const clang::driver::Compilation& compilationToUse)
        : Command(job)
        , compilation(compilationToUse)
    {
        auto arguments = job.getArguments();
        arguments.insert(arguments.begin(), subcommand);
        replaceArguments(std::move(arguments));
    }

    int Execute(llvm::ArrayRef<std::optional<llvm::StringRef>>,
                std::string*,
                bool* executionFailed) const override
    {
        if (executionFailed != nullptr)
            *executionFailed = false;

        const auto all = llvm::ArrayRef<const char*> {getArguments()};

        return runLld(all.drop_front(),
                      llvm::outs(),
                      llvm::errs(),
                      [this] { removeTemporaryFiles(); });
    }

private:
    void removeTemporaryFiles() const
    {
        compilation.CleanupFileList(compilation.getTempFiles());
    }

    const clang::driver::Compilation& compilation;
};

// Points a link job at the C library this process runs with, whose link-time names
// the shipped sysroot does not have.
void useRunningCLibrary(clang::driver::Command& job,
                        const clang::driver::Compilation& compilation)
{
    const auto library = findRunningCLibrary();
    auto arguments = llvm::opt::ArgStringList {};

    for (const auto* argument: job.getArguments())
        for (const auto& resolved: resolveLinkerArgument(library, argument))
            arguments.push_back(compilation.getArgs().MakeArgString(resolved));

    job.replaceArguments(std::move(arguments));
}

void bringJobsInProcess(clang::driver::Compilation& compilation,
                        llvm::StringRef executable)
{
    const auto shipped = usesShippedSysroot(compilation, executable);
    const auto* subcommand =
        compilation.getArgs().MakeArgString(getLinkerCommandName());

    for (auto& job: compilation.getJobs().takeJobs())
    {
        if (isLinkJob(*job))
        {
            if (shipped)
                useRunningCLibrary(*job, compilation);

            job = std::make_unique<LldCommand>(*job, subcommand, compilation);
        }

        // The driver otherwise starts one process per job when there are several.
        job->InProcess = isCc1Job(*job);

        compilation.getJobs().addJob(std::move(job));
    }
}

// Runs one job at a time and refuses to continue after a crash, which leaves
// LLVM's global state undefined.
class InProcessCc1
{
public:
    int operator()(llvm::SmallVectorImpl<const char*>& arguments)
    {
        if (crashed())
        {
            llvm::errs() << "error: skipped because an earlier job crashed\n";
            return 1;
        }

        ++started;
        auto exitCode = runCc1(arguments);
        ++finished;

        return exitCode;
    }

    bool crashed() const { return started != finished; }

private:
    int started = 0;
    int finished = 0;
};

void cleanUpTimers(bool crashed)
{
    if (crashed)
    {
        llvm::BuryPointer(llvm::TimerGroup::acquireTimerGlobals());
        return;
    }

    llvm::TimerGroup::printAll(llvm::errs());
    llvm::TimerGroup::clearAll();
}

int runDriver(const std::string& executable,
              Language language,
              ClangArguments& arguments,
              const llvm::IntrusiveRefCntPtr<llvm::vfs::FileSystem>& files)
{
    auto programName = llvm::sys::path::stem(executable);

    auto options = clang::CreateAndPopulateDiagOpts(arguments);
    auto printer = clang::TextDiagnosticPrinter {llvm::errs(), *options};
    printer.setPrefix(programName.str());

    auto diagnostics = clang::DiagnosticsEngine {
        clang::DiagnosticIDs::create(), *options, &printer, false};
    clang::ProcessWarningOptions(diagnostics, *options, *files, false);

    auto cc1 = InProcessCc1 {};
    auto commandName = getClangCommandName(language);

    auto driver = clang::driver::Driver {executable,
                                         llvm::sys::getDefaultTargetTriple(),
                                         diagnostics,
                                         "clang LLVM compiler",
                                         files};
    // The driver looks for libc++ and libunwind in ../include and ../lib of its own
    // folder, and ours are in include and lib beside the executable.
    driver.Dir = getLibraryDirectory(executable);
    driver.ResourceDir = getResourceDirectory(executable);
    driver.CC1Main = cc1;
    driver.setPrependArg(commandName.c_str());

    llvm::CrashRecoveryContext::Enable(true);

    auto compilation = std::unique_ptr<clang::driver::Compilation> {
        driver.BuildCompilation(arguments)};

    if (compilation == nullptr || compilation->containsError())
        return 1;

    if (reportOtherLinker(*compilation, executable, programName))
        return 1;

    if (reportUnshippedLibrary(*compilation, executable, programName))
        return 1;

    if (!onlyPrintsJobs(*compilation)
        && reportUnsupportedJobs(compilation->getJobs(), executable, programName))
        return 1;

    bringJobsInProcess(*compilation, executable);

    auto failingCommands = FailingCommands {};
    auto exitCode = driver.ExecuteCompilation(*compilation, failingCommands);

    if (exitCode == 0 && !failingCommands.empty())
        exitCode = failingCommands.front().first;

    cleanUpTimers(cc1.crashed() || isLldBroken());

    return exitCode;
}
} // namespace

std::string getClangCommandName(Language language)
{
    return language == Language::cxx ? "c++" : "cc";
}

int runClang(Language language, const std::vector<std::string>& arguments)
{
    clang::noteBottomOfStack();

    if (llvm::sys::Process::FixupStandardFileDescriptors())
        return 1;

    disableExternalSymbolizer();
    llvm::InitializeAllTargets();

    auto executable = getExecutablePath();
    auto clangArguments = ClangArguments {executable.c_str()};

    for (const auto& argument: arguments)
        clangArguments.push_back(argument.c_str());

    auto allocator = llvm::BumpPtrAllocator {};
    auto files = llvm::vfs::getRealFileSystem();

    if (auto error = clang::driver::expandResponseFiles(
            clangArguments, false, allocator, files.get()))
    {
        llvm::errs() << llvm::toString(std::move(error)) << '\n';
        return 1;
    }

    if (clangArguments.size() > 1
        && llvm::StringRef {clangArguments[1]}.starts_with("-cc1"))
        return runCc1(clangArguments);

    auto saver = llvm::StringSaver {allocator};
    addDefaults(clangArguments, executable, saver);
    clangArguments.insert(clangArguments.begin() + 1, getDriverMode(language));

    auto exitCode = runDriver(executable, language, clangArguments, files);

    // Only here, after the driver has removed its temporary files.
    exitIfLldIsBroken(exitCode);

    return exitCode;
}
} // namespace EmbeddedCompiler::Toolchain
