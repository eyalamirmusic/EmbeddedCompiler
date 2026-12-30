#include "BuildState.h"

namespace EmbeddedCompiler
{
namespace
{
std::string getFailureText(int exitCode)
{
    if (exitCode == 0)
        return "Failed: the compiler wrote no file";

    return eacp::Strings::format("Failed (exit code {})", exitCode);
}

std::string getCrashText(int exitCode)
{
    // Windows' exception codes are known by their hexadecimal form.
    const auto code = exitCode < 0
                          ? eacp::Strings::format("0x{:08X}", (unsigned) exitCode)
                          : std::to_string(exitCode);

    return eacp::Strings::format("The compiler crashed (exit code {})", code);
}

std::string getTimeoutText(eacp::Time::MS timeout)
{
    return eacp::Strings::format("Timed out after {:g} s",
                                 (double) timeout.count / 1000.0);
}
} // namespace

BuildState getReadyState()
{
    return {.status = "Ready"};
}

BuildState getBuildingState()
{
    return {.status = "Building...", .canBuild = false, .canCancel = true};
}

BuildState getFinishedState(const BuildResult& result, const BuildSettings& settings)
{
    switch (result.status)
    {
        case BuildStatus::succeeded:
            return {.status = "Succeeded: " + result.file.fileName(),
                    .tone = StatusTone::good};

        case BuildStatus::failed:
            return {.status = getFailureText(result.exitCode),
                    .tone = StatusTone::bad};

        case BuildStatus::crashed:
            return {.status = getCrashText(result.exitCode),
                    .tone = StatusTone::bad};

        case BuildStatus::cancelled:
            return {.status = "Cancelled"};

        case BuildStatus::timedOut:
            return {.status = getTimeoutText(settings.timeout),
                    .tone = StatusTone::bad};

        case BuildStatus::couldNotStart:
            return {.status = "Could not start " + settings.compiler.str(),
                    .tone = StatusTone::bad};
    }

    return getReadyState();
}
} // namespace EmbeddedCompiler
