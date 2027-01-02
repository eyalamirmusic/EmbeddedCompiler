#include "Builder.h"

#include "LineBuffer.h"
#include "PrivateFolder.h"

#include <eacp/Core/Process/BuildRunner.h>
#include <eacp/Core/Threads/AsyncScope.h>

#include <exception>
#include <utility>

namespace EmbeddedCompiler
{
using namespace eacp;

namespace
{
constexpr auto sourceName = "main.cpp";

#if defined(__APPLE__)
constexpr auto sharedLibraryName = "main.dylib";
constexpr auto executableName = "main";
#elif defined(_WIN32)
constexpr auto sharedLibraryName = "main.dll";
constexpr auto executableName = "main.exe";
#else
constexpr auto sharedLibraryName = "main.so";
constexpr auto executableName = "main";
#endif

std::string getFileName(BuildOutput output)
{
    return output == BuildOutput::sharedLibrary ? sharedLibraryName : executableName;
}

Processes::ProcessOptions makeCommand(const BuildSettings& settings,
                                      const FilePath& folder)
{
    auto options = Processes::ProcessOptions {};
    options.executable = Files::absolute(settings.compiler).str();
    options.noWindow = true;
    runInside(folder, options);

    options.arguments.push_back("c++");
    addCompileCache(settings.cacheDirectory, options);

    for (const auto& argument: settings.arguments)
        options.arguments.push_back(argument);

    if (settings.output == BuildOutput::sharedLibrary)
        options.arguments.push_back("-shared");

    for (const auto& argument: {std::string {sourceName},
                                std::string {"-o"},
                                getFileName(settings.output)})
        options.arguments.push_back(argument);

    return options;
}

bool wasEndedByACrash(int exitCode)
{
#ifdef _WIN32
    // The exception's code, such as 0xC0000005. All of them have the highest bit set.
    return exitCode < 0;
#else
    constexpr auto endedBySignal = 128;
    return exitCode > endedBySignal;
#endif
}

BuildStatus getStatus(const Processes::ProcessResult& process)
{
    constexpr auto internalCompilerError = 70;
    constexpr auto executableNotRun = 127;

    if (!process.launched || process.exitCode == executableNotRun)
        return BuildStatus::couldNotStart;

    if (process.exitCode == 0)
        return BuildStatus::succeeded;

    if (process.exitCode == internalCompilerError
        || wasEndedByACrash(process.exitCode))
        return BuildStatus::crashed;

    return BuildStatus::failed;
}

BuildResult makeResult(const Processes::ProcessResult& process, const FilePath& file)
{
    auto result = BuildResult {};
    result.status = getStatus(process);

    if (result.status == BuildStatus::couldNotStart)
        return result;

    result.exitCode = process.exitCode;

    if (result.status != BuildStatus::succeeded)
        return result;

    // An extra argument such as -fsyntax-only leaves nothing to use.
    if (Files::isFile(file))
        result.file = file;
    else
        result.status = BuildStatus::failed;

    return result;
}
} // namespace

struct Builder::Run
{
    explicit Run(const BuildSettings& settings)
        : folder(settings.temporaryDirectory, "-build")
        , file(folder.path() / getFileName(settings.output))
        , runner(makeCommand(settings, folder.path()))
    {
    }

    TemporaryFile folder;
    FilePath file;
    LineBuffer lines;
    std::optional<BuildStatus> stopReason;
    Threads::AsyncScope async;

    // Last, so that the child is gone before its folder is removed.
    Processes::BuildRunner runner;
};

Builder::Builder(BuildSettings settingsToUse)
    : settings(std::move(settingsToUse))
{
}

Builder::~Builder() = default;

void Builder::build(std::string_view source)
{
    current.reset();
    current = std::make_shared<Run>(settings);
    start(*current, source);
}

void Builder::start(Run& run, std::string_view source)
{
    try
    {
        createPrivateFolder(run.folder.path());
        Files::writeFile(run.folder.path() / sourceName, source);
    }
    catch (const std::exception& error)
    {
        run.lines.add(error.what());
        run.async.call([this] { finish({.status = BuildStatus::couldNotStart}); });
        return;
    }

    run.runner.onOutput = [this](std::string_view chunk)
    {
        const auto lines = current->lines.add(chunk);

        if (!lines.empty())
            onOutput(lines);
    };

    run.runner.onFinished = [this](const Processes::ProcessResult& process)
    { finish(makeResult(process, current->file)); };

    run.async.callAfter(settings.timeout, [this] { stop(BuildStatus::timedOut); });
    run.runner.run();
}

void Builder::cancel()
{
    stop(BuildStatus::cancelled);
}

void Builder::stop(BuildStatus reason)
{
    if (current == nullptr || current->stopReason.has_value())
        return;

    current->stopReason = reason;
    current->runner.cancel();
}

bool Builder::isRunning() const
{
    return current != nullptr;
}

void Builder::finish(BuildResult result)
{
    const auto finishing = std::weak_ptr {current};
    const auto lastLine = current->lines.flush();

    if (!lastLine.empty())
        onOutput(lastLine);

    const auto wasReplacedOrDestroyed = finishing.expired();

    if (wasReplacedOrDestroyed)
        return;

    if (current->stopReason.has_value())
        result = {.status = *current->stopReason};

    if (result.status == BuildStatus::succeeded)
        latestSuccess = std::move(current->folder);

    current.reset();
    onFinished(result);
}
} // namespace EmbeddedCompiler
