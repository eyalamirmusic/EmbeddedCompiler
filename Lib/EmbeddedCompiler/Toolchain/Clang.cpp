#include "Toolchain.h"

#include "CachedCompile.h"
#include "Cc1.h"
#include "CompileCache.h"
#include "Lld.h"
#include "Platform.h"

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
#include <llvm/Support/Program.h>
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
using FailingCommands =
    llvm::SmallVector<std::pair<int, const clang::driver::Command*>, 4>;

std::string getExecutablePath()
{
#ifdef __EMSCRIPTEN__
    // A WebAssembly module has no file of its own. The files that ship with the
    // compiler go beside this one, which need not exist.
    return "/EmbeddedCompiler/EmbeddedCompiler";
#else
    return llvm::sys::fs::getMainExecutable(
        nullptr, reinterpret_cast<void*>(&getExecutablePath));
#endif
}

std::string getLibraryDirectory(llvm::StringRef executable)
{
    auto path = llvm::SmallString<256> {Platform::getDataDirectory(executable)};
    llvm::sys::path::append(path, "lib");

    return std::string {path};
}

std::string getResourceDirectory(llvm::StringRef executable)
{
    auto path = llvm::SmallString<256> {getLibraryDirectory(executable)};
    llvm::sys::path::append(path, "clang", CLANG_VERSION_MAJOR_STRING);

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

// Removes our own options, which clang does not know, and returns them. Whatever
// follows "--" is an input file.
template <typename Predicate>
llvm::SmallVector<llvm::StringRef, 1> takeOptions(ClangArguments& arguments,
                                                  Predicate isOption)
{
    auto* end = llvm::find_if(arguments,
                              [](const char* argument)
                              { return llvm::StringRef {argument} == "--"; });
    auto* taken = std::stable_partition(arguments.begin(),
                                        end,
                                        [&](const char* argument)
                                        { return !isOption(argument); });
    auto options = llvm::SmallVector<llvm::StringRef, 1> {taken, end};
    arguments.erase(taken, end);

    return options;
}

bool takeSystemToolchainOption(ClangArguments& arguments)
{
    auto isOption = [](llvm::StringRef argument)
    { return argument == Platform::systemToolchainOption; };

    return !takeOptions(arguments, isOption).empty();
}

// The folder of the last --compile-cache=, or an empty text.
llvm::StringRef takeCompileCacheOption(ClangArguments& arguments)
{
    constexpr auto prefix = llvm::StringLiteral {"--compile-cache="};
    auto isOption = [&](llvm::StringRef argument)
    { return argument.starts_with(prefix); };

    const auto options = takeOptions(arguments, isOption);

    return options.empty() ? llvm::StringRef {}
                           : options.back().drop_front(prefix.size());
}

// Makes the driver plan for lld, name this executable as the linker without
// looking for one on the machine, and use the platform's defaults. These go before
// the user's own arguments, so that the user's win.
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
        Platform::DefaultArguments {"--start-no-unused-arguments",
                                    "-fuse-ld=lld",
                                    saver.save("--ld-path=" + executable).data()};

    defaults.append(
        Platform::getDefaultArguments(userArguments, executable, useShipped, saver));
    defaults.push_back("--end-no-unused-arguments");

    arguments.insert(arguments.begin() + 1, defaults.begin(), defaults.end());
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
        if (isCc1Job(job) || Platform::findBuiltInTool(job) != nullptr)
            continue;

        const auto linksHere =
            isLinkJob(job)
            && Platform::isBuiltInLinker(job.getExecutable(), executable);
        const auto& target = job.getCreator().getToolChain().getTriple();

        if (linksHere && Platform::canLinkFor(target))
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

class BuiltInToolCommand final : public clang::driver::Command
{
public:
    BuiltInToolCommand(const Command& job, Platform::BuiltInTool toolToUse)
        : Command(job)
        , tool(toolToUse)
    {
    }

    int Execute(llvm::ArrayRef<std::optional<llvm::StringRef>>,
                std::string*,
                bool* executionFailed) const override
    {
        if (executionFailed != nullptr)
            *executionFailed = false;

        return tool(getArguments());
    }

private:
    Platform::BuiltInTool tool;
};

void bringJobsInProcess(clang::driver::Compilation& compilation,
                        llvm::StringRef executable)
{
    const auto* subcommand =
        compilation.getArgs().MakeArgString(getLinkerCommandName());

    for (auto& job: compilation.getJobs().takeJobs())
    {
        if (isLinkJob(*job))
        {
            Platform::prepareLinkJob(*job, compilation, executable);
            job = std::make_unique<LldCommand>(*job, subcommand, compilation);
        }
        else if (const auto tool = Platform::findBuiltInTool(*job))
        {
            job = std::make_unique<BuiltInToolCommand>(*job, tool);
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
    explicit InProcessCc1(std::optional<CompileCache> cacheToUse)
        : cache(std::move(cacheToUse))
    {
    }

    int operator()(llvm::SmallVectorImpl<const char*>& arguments)
    {
        // All of them are done again.
        if (cacheCrashed)
            return 1;

        if (crashed())
        {
            llvm::errs() << "error: skipped because an earlier job crashed\n";
            return 1;
        }

        ++started;
        auto exitCode = run(arguments);
        ++finished;

        return exitCode;
    }

    bool crashed() const { return started != finished; }

    // The command has to be run again then, in another process and without the cache.
    bool hasCacheCrashed() const { return cacheCrashed; }

private:
    int run(llvm::SmallVectorImpl<const char*>& arguments)
    {
        if (!cache)
            return runCc1(arguments);

        const auto result = runCc1WithCache(arguments, *cache);

        if (result == CachedCompile::notPossible)
            return runCc1(arguments);

        cacheCrashed = result == CachedCompile::crashed;

        return result == CachedCompile::succeeded ? 0 : 1;
    }

    std::optional<CompileCache> cache;
    bool cacheCrashed = false;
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

// Returns nothing if the cache crashed.
std::optional<int>
    runDriver(const std::string& executable,
              Language language,
              ClangArguments& arguments,
              llvm::StringRef cacheFolder,
              const llvm::IntrusiveRefCntPtr<llvm::vfs::FileSystem>& files)
{
    auto programName = llvm::sys::path::stem(executable);

    auto options = clang::CreateAndPopulateDiagOpts(arguments);
    auto printer = clang::TextDiagnosticPrinter {llvm::errs(), *options};
    printer.setPrefix(programName.str());

    auto diagnostics = clang::DiagnosticsEngine {
        clang::DiagnosticIDs::create(), *options, &printer, false};
    clang::ProcessWarningOptions(diagnostics, *options, *files, false);

    auto cc1 = InProcessCc1 {CompileCache::open(cacheFolder, executable)};
    auto commandName = getClangCommandName(language);

    auto driver = clang::driver::Driver {executable,
                                         llvm::sys::getDefaultTargetTriple(),
                                         diagnostics,
                                         "clang LLVM compiler",
                                         files};
    // The driver looks for libc++ and libunwind in ../include and ../lib of its own
    // folder, and ours are in include and lib of the data directory. On macOS there is
    // no include, so that the driver goes on to the SDK's libc++.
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

    if (Platform::reportMissingFiles(*compilation, executable, programName))
        return 1;

    if (!onlyPrintsJobs(*compilation)
        && reportUnsupportedJobs(compilation->getJobs(), executable, programName))
        return 1;

    bringJobsInProcess(*compilation, executable);

    auto failingCommands = FailingCommands {};
    auto exitCode = driver.ExecuteCompilation(*compilation, failingCommands);

    if (exitCode == 0 && !failingCommands.empty())
        exitCode = failingCommands.front().first;

    cleanUpTimers(cc1.crashed() || cc1.hasCacheCrashed() || isLldBroken());

    if (cc1.hasCacheCrashed())
        return std::nullopt;

    return exitCode;
}

// Runs the command in a process of its own. The arguments start with the executable,
// and have no option for the cache any more.
int runWithoutCache(Language language, const ClangArguments& arguments)
{
    // There are no other processes on the web. Who started this one does it again after
    // the exit code of an internal compiler error: see CompileWorker.js.
    constexpr auto internalCompilerError = 70;

    if (!Platform::canStartProcesses())
        return internalCompilerError;

    const auto executable = llvm::StringRef {arguments.front()};
    const auto commandName = getClangCommandName(language);
    auto command = llvm::SmallVector<llvm::StringRef, 256> {executable, commandName};
    command.append(arguments.begin() + 1, arguments.end());

    auto message = std::string {"the standard input is already read"};
    auto hasFailed = true;
    auto exitCode = 1;

    if (!llvm::is_contained(command, "-"))
        exitCode = llvm::sys::ExecuteAndWait(
            executable, command, std::nullopt, {}, 0, 0, &message, &hasFailed);

    if (hasFailed)
        llvm::errs() << llvm::sys::path::stem(executable)
                     << ": error: a crash while using the compile cache: " << message
                     << '\n';

    return exitCode < 0 ? 1 : exitCode;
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
    const auto cacheFolder = takeCompileCacheOption(clangArguments);
    const auto ownArguments = clangArguments;
    addDefaults(clangArguments, executable, saver);
    clangArguments.insert(clangArguments.begin() + 1, getDriverMode(language));

    const auto exitCode =
        runDriver(executable, language, clangArguments, cacheFolder, files);

    if (!exitCode)
        return runWithoutCache(language, ownArguments);

    // Only here, after the driver has removed its temporary files.
    exitIfLldIsBroken(*exitCode);

    return *exitCode;
}
} // namespace EmbeddedCompiler::Toolchain
