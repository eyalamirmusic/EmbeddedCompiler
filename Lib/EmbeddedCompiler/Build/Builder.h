#pragma once

#include "CacheDirectory.h"

#include <eacp/Core/Utils/Files.h>
#include <eacp/Core/Utils/TemporaryFile.h>
#include <eacp/Core/Utils/Time.h>

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace EmbeddedCompiler
{
enum class BuildOutput
{
    // Not supported on the web.
    sharedLibrary,
    executable
};

struct BuildSettings
{
    // An EmbeddedCompiler executable. The web always uses the module beside the page.
    eacp::FilePath compiler = eacp::Files::executablePath();

    // Extra arguments for its c++ command, which runs in a temporary folder: paths
    // in them have to be absolute.
    eacp::Vector<std::string> arguments;

    BuildOutput output = BuildOutput::sharedLibrary;
    eacp::Time::MS timeout {60'000};

    // Each build gets a folder of its own in here.
    eacp::FilePath temporaryDirectory = eacp::FilePath::tempDirectory();

    // Keeps the results of builds, which makes later ones faster. Empty for none. The
    // web has no such folder: unless this is empty, it keeps those of the latest build
    // in memory.
    eacp::FilePath cacheDirectory = getDefaultCacheDirectory();
};

enum class BuildStatus
{
    succeeded,
    failed,
    crashed,
    cancelled,
    timedOut,
    couldNotStart
};

struct BuildResult
{
    BuildStatus status = BuildStatus::failed;

    static constexpr auto noExitCode = -1;

    // The compiler's own. Only for succeeded, failed and crashed. After a crash on
    // Windows it is the exception's code, which is negative as an int, and on the web
    // there is none.
    int exitCode = noExitCode;

    // The built file. Only for succeeded.
    eacp::FilePath file {};
};

// In bytes.
struct DownloadProgress
{
    std::int64_t loaded = 0;
    std::int64_t total = 0;
};

// Compiles and links one source text by running EmbeddedCompiler as a child process, or
// on the web in a worker. Main thread only. The callbacks run from the event loop, never inside build() or
// cancel(), and may start another build or destroy the Builder.
class Builder
{
public:
    explicit Builder(BuildSettings settingsToUse = {});
    ~Builder();

    Builder(const Builder&) = delete;
    Builder& operator=(const Builder&) = delete;
    Builder(Builder&&) = delete;
    Builder& operator=(Builder&&) = delete;

    // Ends a build that is still running, without any further callbacks from it.
    void build(std::string_view source);

    // onFinished still follows, with BuildStatus::cancelled.
    void cancel();

    [[nodiscard]] bool isRunning() const;

    // Take effect at the next build().
    BuildSettings settings;

    // Only on the web, whose first build may have to download the compiler. The timeout
    // starts after that.
    std::function<void(const DownloadProgress& progress)> onDownload =
        [](const DownloadProgress&) {};

    // Whole lines, except that the last one may lack its line break.
    std::function<void(std::string_view lines)> onOutput = [](std::string_view) {};

    // The built file lasts until the next build that succeeds, or until the Builder
    // is destroyed. Windows keeps one that is still loaded or running, and nothing
    // removes it later.
    std::function<void(const BuildResult& result)> onFinished =
        [](const BuildResult&) {};

private:
    struct Run;

    void start(Run& run, std::string_view source);
    void stop(BuildStatus reason);
    void finish(BuildResult result);

    std::optional<eacp::TemporaryFile> latestSuccess;
    std::shared_ptr<Run> current;
};
} // namespace EmbeddedCompiler
