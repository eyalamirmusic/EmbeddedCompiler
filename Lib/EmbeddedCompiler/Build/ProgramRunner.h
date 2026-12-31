#pragma once

#include <eacp/Core/Utils/FilePath.h>

#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <string_view>

namespace EmbeddedCompiler
{
enum class ProgramStatus
{
    exited,
    crashed,
    stopped,
    wroteTooMuch
};

struct ProgramResult
{
    ProgramStatus status = ProgramStatus::exited;

    // Only for exited.
    int exitCode = -1;

    // Only for crashed.
    std::string crashMessage {};
};

// Whether the app runs what it has built. Only on the web, where nothing else could.
bool canRunPrograms();

// Runs a built executable, without input. Main thread only. The callbacks run from the
// event loop, never inside run() or stop(), and may destroy the ProgramRunner or run
// another program.
class ProgramRunner
{
public:
    ProgramRunner();
    ~ProgramRunner();

    ProgramRunner(const ProgramRunner&) = delete;
    ProgramRunner& operator=(const ProgramRunner&) = delete;
    ProgramRunner(ProgramRunner&&) = delete;
    ProgramRunner& operator=(ProgramRunner&&) = delete;

    // A program that writes more is stopped: it does not wait for its output to be
    // read, so an endless one would use up the page's time and memory.
    static constexpr auto maximumOutput = std::size_t {1'000'000};
    static constexpr auto maximumWrites = 100'000;

    // Ends a program that is still running, without any further callbacks from it.
    void run(const eacp::FilePath& file);

    // onFinished still follows, with ProgramStatus::stopped.
    void stop();

    [[nodiscard]] bool isRunning() const;

    // Whole UTF-8 characters, standard output and errors alike, a few times a second.
    std::function<void(std::string_view text)> onOutput = [](std::string_view) {};

    std::function<void(const ProgramResult& result)> onFinished =
        [](const ProgramResult&) {};

private:
    struct Run;

    void finish(ProgramResult result);

    std::shared_ptr<Run> current;
};
} // namespace EmbeddedCompiler
