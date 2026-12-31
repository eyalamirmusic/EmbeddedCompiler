#include "Builder.h"

#include "LineBuffer.h"

#include <eacp/Core/Process/WasmJob.h>
#include <eacp/Core/Threads/AsyncScope.h>
#include <eacp/Core/Utils/Strings.h>

#include <ResEmbed/ResEmbed.h>

#include <sstream>
#include <utility>

// A page cannot start the app as a child process, so the compiler is a WebAssembly module
// in a web worker of its own. The first build of a visit gets it, in a job that has no
// module to run. Its code passes through here once, to be compiled for all builds, and
// the libraries and headers never do: the worker takes them from the browser's cache.
namespace EmbeddedCompiler
{
using namespace eacp;

namespace
{
constexpr auto sourceName = "main.cpp";
constexpr auto outputName = "main.wasm";

struct Compiler
{
    Processes::WasmModule module;

    // Where CompileWorker.js finds the rest.
    Vector<Processes::EnvironmentVariable> addresses;
};

std::optional<Compiler>& getDownloadedCompiler()
{
    static auto compiler = std::optional<Compiler> {};
    return compiler;
}

Processes::WasmModule makeEmptyModule()
{
    constexpr std::uint8_t header[] = {0, 'a', 's', 'm', 1, 0, 0, 0};
    return Processes::WasmModule {header};
}

std::string getWorkerScript(const std::string& name)
{
    return ResEmbed::get(name, "BuildWorkers").toString();
}

Compiler makeCompiler(const Vector<Processes::WasmJobFile>& files)
{
    auto module = makeEmptyModule();
    auto addresses = Vector<Processes::EnvironmentVariable> {};

    for (const auto& file: files)
    {
        if (file.path == "module")
            module = Processes::WasmModule {Strings::asBytes(file.contents)};
        else
            addresses.push_back({file.path, file.contents});
    }

    return {std::move(module), std::move(addresses)};
}

std::string getCrashText(const Processes::WasmJobResult& result)
{
    if (result.stackOverflowed)
        return "The compiler used all of the browser's stack. The source may nest "
               "templates too deeply.";

    return Strings::concat("The compiler crashed: ", result.crashMessage);
}

BuildStatus getStatus(const Processes::WasmJobResult& result)
{
    constexpr auto internalCompilerError = 70;

    if (result.status == Processes::WasmJobStatus::crashed
        || result.exitCode == internalCompilerError)
        return BuildStatus::crashed;

    // An extra argument such as -fsyntax-only leaves nothing to use.
    if (result.exitCode != 0 || result.outputFiles.empty())
        return BuildStatus::failed;

    return BuildStatus::succeeded;
}
} // namespace

struct Builder::Run
{
    Run(Builder& builderToUse, std::string_view sourceToUse)
        : builder(builderToUse)
        , settings(builder.settings)
        , source(sourceToUse)
        , folder(settings.temporaryDirectory, "-build")
    {
    }

    void download();
    void showProgress(std::string_view text);
    void finishDownload(const Processes::WasmJobResult& result);

    void compile(const Compiler& compiler);
    void addOutput(std::string_view text);
    void finishCompilation(const Processes::WasmJobResult& result);

    Builder& builder;

    // As they were at build(), for after a download.
    const BuildSettings settings;
    std::string source;
    TemporaryFile folder;
    LineBuffer progress;
    LineBuffer lines;
    std::optional<BuildStatus> stopReason;
    Threads::AsyncScope async;
    std::optional<Processes::WasmJob> job;
};

void Builder::Run::download()
{
    auto options = Processes::WasmJobOptions {};
    options.workerScript = getWorkerScript("DownloadWorker.js");
    options.outputPaths = {"module", "script", "sysroot"};
    options.onOutput = [this](std::string_view text) { showProgress(text); };
    options.onFinished = [this](const Processes::WasmJobResult& result)
    { finishDownload(result); };

    job.emplace(makeEmptyModule(), std::move(options));
}

void Builder::Run::showProgress(std::string_view text)
{
    auto numbers = std::istringstream {progress.add(text)};
    auto latest = DownloadProgress {};
    auto next = DownloadProgress {};

    while (numbers >> next.loaded >> next.total)
        latest = next;

    if (latest.total > 0)
        builder.onDownload(latest);
}

void Builder::Run::finishDownload(const Processes::WasmJobResult& result)
{
    if (result.status == Processes::WasmJobStatus::exited)
    {
        auto& compiler = getDownloadedCompiler();
        compiler = makeCompiler(result.outputFiles);
        compile(*compiler);
        return;
    }

    if (result.status == Processes::WasmJobStatus::crashed)
        lines.add(Strings::concat("The compiler could not be downloaded: ",
                                  result.crashMessage,
                                  ". The site may have been updated: copy your "
                                  "source and reload the page."));

    builder.finish({.status = BuildStatus::couldNotStart});
}

void Builder::Run::compile(const Compiler& compiler)
{
    auto options = Processes::WasmJobOptions {};
    options.workerScript = getWorkerScript("CompileWorker.js");
    options.programName = "EmbeddedCompiler";
    options.environment = compiler.addresses;
    options.arguments.push_back("c++");

    for (const auto& argument: settings.arguments)
        options.arguments.push_back(argument);

    if (settings.output == BuildOutput::sharedLibrary)
        options.arguments.push_back("-shared");

    for (const auto& argument: {sourceName, "-o", outputName})
        options.arguments.push_back(argument);

    options.inputFiles.push_back({sourceName, std::move(source)});
    options.outputPaths.push_back(outputName);
    options.onOutput = [this](std::string_view text) { addOutput(text); };
    options.onErrorOutput = options.onOutput;
    options.onFinished = [this](const Processes::WasmJobResult& result)
    { finishCompilation(result); };

    async.callAfter(settings.timeout,
                    [this] { builder.stop(BuildStatus::timedOut); });
    job.emplace(compiler.module, std::move(options));
}

void Builder::Run::addOutput(std::string_view text)
{
    const auto completed = lines.add(text);

    if (!completed.empty())
        builder.onOutput(completed);
}

void Builder::Run::finishCompilation(const Processes::WasmJobResult& result)
{
    if (result.status == Processes::WasmJobStatus::crashed)
        lines.add(getCrashText(result));

    auto finished =
        BuildResult {.status = getStatus(result), .exitCode = result.exitCode};

    if (finished.status == BuildStatus::succeeded)
    {
        finished.file = folder.path() / outputName;
        Files::writeFile(finished.file, result.outputFiles.front().contents);
    }

    builder.finish(finished);
}

Builder::Builder(BuildSettings settingsToUse)
    : settings(std::move(settingsToUse))
{
}

Builder::~Builder() = default;

void Builder::build(std::string_view source)
{
    current.reset();
    current = std::make_shared<Run>(*this, source);

    if (const auto& compiler = getDownloadedCompiler())
        current->compile(*compiler);
    else
        current->download();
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
    current->job->terminate();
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
