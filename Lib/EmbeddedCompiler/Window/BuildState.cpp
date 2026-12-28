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
            return {.status = eacp::Strings::format(
                        "The compiler crashed (exit code {})", result.exitCode),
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
