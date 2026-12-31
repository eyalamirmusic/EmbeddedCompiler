#include "ProgramRunner.h"

#include <eacp/Core/Process/WasmJob.h>
#include <eacp/Core/Threads/AsyncScope.h>
#include <eacp/Core/Utils/Files.h>
#include <eacp/Core/Utils/Strings.h>

#include <optional>
#include <utility>

namespace EmbeddedCompiler
{
using namespace eacp;

namespace
{
constexpr auto outputInterval = Time::MS {50};

ProgramResult makeResult(const Processes::WasmJobResult& job)
{
    if (job.status == Processes::WasmJobStatus::crashed)
        return {.status = ProgramStatus::crashed, .crashMessage = job.crashMessage};

    return {.status = ProgramStatus::exited, .exitCode = job.exitCode};
}
} // namespace

struct ProgramRunner::Run
{
    Run(ProgramRunner& runnerToUse, const FilePath& file);

    void addOutput(std::string_view text);
    void showOutput();
    void stop(ProgramStatus reason);

    ProgramRunner& runner;

    // Not shown yet. Every write is a message of its own, and there can be thousands
    // between two frames.
    std::string pending;
    std::size_t size = 0;
    int writes = 0;

    std::optional<ProgramStatus> stopReason;
    Threads::AsyncScope async;
    std::optional<Processes::WasmJob> job;
};

ProgramRunner::Run::Run(ProgramRunner& runnerToUse, const FilePath& file)
    : runner(runnerToUse)
{
    auto options = Processes::WasmJobOptions {};
    options.programName = file.fileName();
    options.onOutput = [this](std::string_view text) { addOutput(text); };
    options.onErrorOutput = options.onOutput;
    options.onFinished = [this](const Processes::WasmJobResult& result)
    { runner.finish(makeResult(result)); };

    const auto program = Files::readFile(file);
    job.emplace(Processes::WasmModule {Strings::asBytes(program)},
                std::move(options));
}

void ProgramRunner::Run::addOutput(std::string_view text)
{
    if (pending.empty())
        async.callAfter(outputInterval, [this] { showOutput(); });

    pending += text;
    size += text.size();
    ++writes;

    if (size > maximumOutput || writes > maximumWrites)
        stop(ProgramStatus::wroteTooMuch);
}

void ProgramRunner::Run::showOutput()
{
    const auto text = std::exchange(pending, {});

    if (!text.empty())
        runner.onOutput(text);
}

void ProgramRunner::Run::stop(ProgramStatus reason)
{
    if (stopReason.has_value())
        return;

    stopReason = reason;
    job->terminate();
}

ProgramRunner::ProgramRunner() = default;
ProgramRunner::~ProgramRunner() = default;

bool canRunPrograms()
{
    return true;
}

void ProgramRunner::run(const FilePath& file)
{
    current.reset();
    current = std::make_shared<Run>(*this, file);
}

void ProgramRunner::stop()
{
    if (current != nullptr)
        current->stop(ProgramStatus::stopped);
}

bool ProgramRunner::isRunning() const
{
    return current != nullptr;
}

void ProgramRunner::finish(ProgramResult result)
{
    const auto finishing = std::weak_ptr {current};
    current->showOutput();

    const auto wasReplacedOrDestroyed = finishing.expired();

    if (wasReplacedOrDestroyed)
        return;

    if (current->stopReason.has_value())
        result = {.status = *current->stopReason};

    current.reset();
    onFinished(result);
}
} // namespace EmbeddedCompiler
