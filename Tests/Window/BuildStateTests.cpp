#include <EmbeddedCompiler/Window/BuildState.h>

#include <NanoTest/NanoTest.h>

using namespace nano;
using namespace EmbeddedCompiler;

namespace
{
BuildSettings makeSettings()
{
    auto settings = BuildSettings {};
    settings.compiler = "/tools/EmbeddedCompiler";
    settings.timeout = eacp::Time::MS {1'500};
    return settings;
}

BuildState finish(const BuildResult& result)
{
    return getFinishedState(result, makeSettings());
}
} // namespace

auto tEnabled = test("BuildState/cancelIsOnlyForARunningBuild") = []
{
    check(getReadyState().canBuild);
    check(!getReadyState().canCancel);

    check(!getBuildingState().canBuild);
    check(getBuildingState().canCancel);

    for (const auto status: {BuildStatus::succeeded,
                             BuildStatus::failed,
                             BuildStatus::crashed,
                             BuildStatus::cancelled,
                             BuildStatus::timedOut,
                             BuildStatus::couldNotStart})
    {
        const auto state = finish({.status = status});
        check(state.canBuild);
        check(!state.canCancel);
        check(!state.status.empty());
    }
};

auto tSucceeded = test("BuildState/successNamesOnlyTheFile") = []
{
    const auto state = finish(
        {.status = BuildStatus::succeeded, .exitCode = 0, .file = "/tmp/a/main.so"});

    check(state.status == "Succeeded: main.so");
    check(state.tone == StatusTone::good);
};

auto tProblems = test("BuildState/problemsAreWorded") = []
{
    const auto failed = finish({.status = BuildStatus::failed, .exitCode = 1});
    check(failed.status == "Failed (exit code 1)");
    check(failed.tone == StatusTone::bad);

    check(finish({.status = BuildStatus::failed, .exitCode = 0}).status
          == "Failed: the compiler wrote no file");
    check(finish({.status = BuildStatus::crashed, .exitCode = 139}).status
          == "The compiler crashed (exit code 139)");
    check(
        finish({.status = BuildStatus::crashed, .exitCode = (int) 0xC0000005}).status
        == "The compiler crashed (exit code 0xC0000005)");
    check(finish({.status = BuildStatus::timedOut}).status
          == "Timed out after 1.5 s");
    check(finish({.status = BuildStatus::couldNotStart}).status
          == "Could not start /tools/EmbeddedCompiler");
};

auto tCancelled = test("BuildState/cancellingIsNotAProblem") = []
{
    const auto state = finish({.status = BuildStatus::cancelled});

    check(state.status == "Cancelled");
    check(state.tone == StatusTone::neutral);
};
