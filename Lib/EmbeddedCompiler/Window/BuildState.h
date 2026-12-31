#pragma once

#include <EmbeddedCompiler/Build/Builder.h>
#include <EmbeddedCompiler/Build/ProgramRunner.h>

#include <string>

namespace EmbeddedCompiler
{
enum class StatusTone
{
    neutral,
    good,
    bad
};

// What the toolbar shows.
struct BuildState
{
    std::string status;
    StatusTone tone = StatusTone::neutral;
    bool canBuild = true;
    bool canCancel = false;
};

BuildState getReadyState();
BuildState getBuildingState();

// The settings are those the build ran with.
BuildState getFinishedState(const BuildResult& result,
                            const BuildSettings& settings);

// Only where the app downloads its compiler and runs what it has built.
BuildState getDownloadingState(const DownloadProgress& progress);
BuildState getRunningState();
BuildState getEndedState(const ProgramResult& result);
} // namespace EmbeddedCompiler
