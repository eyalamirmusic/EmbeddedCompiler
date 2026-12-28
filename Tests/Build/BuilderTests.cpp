#include <EmbeddedCompiler/Build/Builder.h>

#include <eacp/Core/Plugins/DynamicLibrary.h>
#include <eacp/Core/Process/Process.h>
#include <eacp/Core/Threads/EventLoop.h>

#include <NanoTest/NanoTest.h>

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <filesystem>

using namespace nano;
using namespace eacp;
using namespace EmbeddedCompiler;

namespace
{
constexpr auto enoughForAnyBuild = Time::MS {60'000};
constexpr auto enoughForStrayCallbacks = Time::MS {300};
constexpr auto promptly = 5'000.0;

const auto answerSource = std::string {"extern \"C\" int answer() { return 42; }\n"};
const auto brokenSource = std::string {"int first;\nint second = missing;\n"};

bool contains(const std::string& text, const std::string& part)
{
    return text.find(part) != std::string::npos;
}

struct Folders
{
    Folders() { Files::createDirectories(builds); }

    bool hasNoBuilds() const { return std::filesystem::is_empty(builds.str()); }

    TemporaryFile root;
    FilePath builds = root.path() / "builds";
};

// Source text whose compilation says "started" and then waits forever, by reading a
// pipe that nothing writes to.
struct EndlessSource
{
    explicit EndlessSource(const Folders& folders)
        : pipe(folders.root.path() / "pipe.h")
    {
        check(::mkfifo(pipe.c_str(), S_IRUSR | S_IWUSR) == 0);
    }

    std::string text() const
    {
        return "#warning started\n#include \"" + pipe.str() + "\"\n";
    }

    // Lets the compiler go on when it is still there.
    bool isBeingCompiled() const
    {
        const auto writer = ::open(pipe.c_str(), O_WRONLY | O_NONBLOCK);

        if (writer < 0)
            return false;

        ::close(writer);
        return true;
    }

    FilePath pipe;
};

struct Recorder
{
    explicit Recorder(const Folders& folders)
    {
        auto settings = BuildSettings {};
        settings.compiler = EMBEDDED_COMPILER_APP;
        settings.temporaryDirectory = folders.builds;
        builder.emplace(settings);

        builder->onOutput = [this](std::string_view lines) { output += lines; };
        builder->onFinished = [this](const BuildResult& result)
        {
            outputAtFinish = output;
            results.push_back(result);
        };
    }

    bool waitForResults(int count)
    {
        return Threads::runEventLoopUntil(
            [&] { return (int) results.size() >= count; }, enoughForAnyBuild);
    }

    BuildResult build(const std::string& source)
    {
        const auto count = (int) results.size() + 1;
        builder->build(source);

        if (!waitForResults(count))
            return {.status = BuildStatus::timedOut};

        return results.back();
    }

    bool startEndless(const EndlessSource& source)
    {
        builder->build(source.text());

        return Threads::runEventLoopUntil(
            [&] { return contains(output, "started"); }, enoughForAnyBuild);
    }

    std::optional<Builder> builder;
    std::string output;
    std::string outputAtFinish;
    Vector<BuildResult> results;
};

int callAnswer(const FilePath& path)
{
    auto library = Plugins::DynamicLibrary {path};
    auto answer = library.findFunction<int (*)()>("answer");

    return answer == nullptr ? 0 : answer();
}
} // namespace

auto tLibrary = test("Build/goodSourceGivesALoadableLibrary") = []
{
    auto folders = Folders {};
    auto recorder = Recorder {folders};

    recorder.builder->build(answerSource);
    check(recorder.builder->isRunning());
    check(recorder.results.empty());
    check(recorder.waitForResults(1));

    const auto result = recorder.results[0];

    check(result.status == BuildStatus::succeeded);
    check(result.exitCode == 0);
    check(callAnswer(result.file) == 42);
#ifdef __APPLE__
    check(result.file.str().ends_with("/main.dylib"));
#else
    check(result.file.str().ends_with("/main.so"));
#endif
    check(recorder.output.empty());
    check(!recorder.builder->isRunning());
};

auto tExecutable = test("Build/executableUsesTheExtraArguments") = []
{
    auto folders = Folders {};
    auto recorder = Recorder {folders};
    recorder.builder->settings.output = BuildOutput::executable;
    recorder.builder->settings.arguments = {"-std=c++20", "-DEXIT_CODE=7"};

    const auto result = recorder.build("int main() { return EXIT_CODE; }\n");

    check(result.status == BuildStatus::succeeded);
    check(Processes::run(result.file.str()).exitCode == 7);
};

auto tBroken = test("Build/brokenSourceFailsAndNamesTheLine") = []
{
    auto folders = Folders {};
    auto recorder = Recorder {folders};

    const auto result = recorder.build(brokenSource);

    check(result.status == BuildStatus::failed);
    check(result.exitCode == 1);
    check(result.file.empty());
    check(recorder.output.starts_with("main.cpp:2:"));
    check(recorder.outputAtFinish == recorder.output);
    check(folders.hasNoBuilds());
};

auto tNoFile = test("Build/succeedingWithoutAFileIsAFailure") = []
{
    auto folders = Folders {};
    auto recorder = Recorder {folders};
    recorder.builder->settings.arguments = {"-fsyntax-only"};

    const auto result = recorder.build(answerSource);

    check(result.status == BuildStatus::failed);
    check(result.exitCode == 0);
    check(folders.hasNoBuilds());
};

auto tCancel = test("Build/cancelEndsALongCompileAndLeavesNoFiles") = []
{
    auto folders = Folders {};
    auto source = EndlessSource {folders};
    auto recorder = Recorder {folders};

    check(recorder.startEndless(source));
    check(!folders.hasNoBuilds());

    auto stopwatch = Time::Stopwatch {};
    recorder.builder->cancel();
    check(recorder.results.empty());
    check(recorder.waitForResults(1));
    check(stopwatch.elapsedMilliseconds() < promptly);

    check(recorder.results[0].status == BuildStatus::cancelled);
    check(!source.isBeingCompiled());
    check(folders.hasNoBuilds());

    recorder.builder->cancel();
    Threads::runEventLoopFor(enoughForStrayCallbacks);
    check(recorder.results.size() == 1);
};

auto tTimeout = test("Build/timeoutEndsALongCompileAndLeavesNoFiles") = []
{
    auto folders = Folders {};
    auto source = EndlessSource {folders};
    auto recorder = Recorder {folders};
    recorder.builder->settings.timeout = Time::MS {1'000};

    const auto result = recorder.build(source.text());

    check(result.status == BuildStatus::timedOut);
    check(!source.isBeingCompiled());
    check(folders.hasNoBuilds());
};

auto tOldTimeout = test("Build/timeoutOfAReplacedBuildSparesTheNext") = []
{
    auto folders = Folders {};
    auto source = EndlessSource {folders};
    auto recorder = Recorder {folders};

    recorder.builder->settings.timeout = Time::MS {1'000};
    recorder.builder->build(answerSource);
    recorder.builder->settings.timeout = enoughForAnyBuild;
    check(recorder.startEndless(source));

    Threads::runEventLoopFor(Time::MS {1'500});
    check(recorder.results.empty());
    check(recorder.builder->isRunning());
};

auto tCrash = test("Build/compilerCrashIsReportedAsOne") = []
{
    auto folders = Folders {};
    auto recorder = Recorder {folders};

    const auto crash = recorder.build("#pragma clang __debug crash\n");

    check(crash.status == BuildStatus::crashed);
    check(crash.exitCode > 128);
    check(folders.hasNoBuilds());

    const auto internalError =
        recorder.build("#pragma clang __debug llvm_fatal_error\n");

    check(internalError.status == BuildStatus::crashed);
    check(internalError.exitCode == 70);
    check(folders.hasNoBuilds());
};

auto tMissing = test("Build/missingCompilerCouldNotStart") = []
{
    auto folders = Folders {};
    auto recorder = Recorder {folders};
    recorder.builder->settings.compiler = folders.root.path() / "absent";

    const auto result = recorder.build(answerSource);

    check(result.status == BuildStatus::couldNotStart);
    check(folders.hasNoBuilds());
};

auto tUnwritable = test("Build/unusableTemporaryDirectoryCouldNotStart") = []
{
    auto folders = Folders {};
    auto recorder = Recorder {folders};
    auto file = folders.root.path() / "file";
    Files::writeFile(file, "text");
    recorder.builder->settings.temporaryDirectory = file;

    recorder.builder->build(answerSource);
    check(recorder.results.empty());
    check(recorder.waitForResults(1));

    check(recorder.results[0].status == BuildStatus::couldNotStart);
    check(!recorder.output.empty());
};

auto tReplace = test("Build/newBuildReplacesARunningOne") = []
{
    auto folders = Folders {};
    auto source = EndlessSource {folders};
    auto recorder = Recorder {folders};
    check(recorder.startEndless(source));

    recorder.output.clear();
    recorder.builder->build(answerSource);
    check(!source.isBeingCompiled());
    check(recorder.waitForResults(1));
    Threads::runEventLoopFor(enoughForStrayCallbacks);

    check(recorder.results.size() == 1);
    check(recorder.results[0].status == BuildStatus::succeeded);
    check(callAnswer(recorder.results[0].file) == 42);
    check(recorder.output.empty());
};

auto tLatest = test("Build/latestBuiltFileLastsUntilTheNextSuccess") = []
{
    auto folders = Folders {};
    auto recorder = Recorder {folders};

    const auto first = recorder.build(answerSource).file;
    check(Files::isFile(first));

    recorder.build(brokenSource);
    check(Files::isFile(first));

    const auto second = recorder.build(answerSource).file;
    check(Files::isFile(second));
    check(!Files::exists(first));

    recorder.builder.reset();
    check(folders.hasNoBuilds());
};

auto tDestroy = test("Build/destroyingEndsTheBuildSilently") = []
{
    auto folders = Folders {};
    auto source = EndlessSource {folders};
    auto recorder = Recorder {folders};
    check(recorder.startEndless(source));

    recorder.output.clear();
    recorder.builder.reset();
    check(!source.isBeingCompiled());
    check(folders.hasNoBuilds());

    Threads::runEventLoopFor(enoughForStrayCallbacks);
    check(recorder.output.empty());
    check(recorder.results.empty());
};

auto tDestroyInOutput = test("Build/outputCallbackMayDestroyTheBuilder") = []
{
    auto folders = Folders {};
    auto source = EndlessSource {folders};
    auto recorder = Recorder {folders};
    recorder.builder->onOutput = [&recorder](std::string_view)
    { recorder.builder.reset(); };

    recorder.builder->build(source.text());
    check(Threads::runEventLoopUntil([&] { return !recorder.builder.has_value(); },
                                     enoughForAnyBuild));

    Threads::runEventLoopFor(enoughForStrayCallbacks);
    check(recorder.results.empty());
    check(!source.isBeingCompiled());
    check(folders.hasNoBuilds());
};

auto tBuildInFinished = test("Build/finishedCallbackMayStartAnotherBuild") = []
{
    auto folders = Folders {};
    auto recorder = Recorder {folders};
    recorder.builder->onFinished = [&recorder](const BuildResult& result)
    {
        recorder.results.push_back(result);

        if (recorder.results.size() == 1)
            recorder.builder->build(answerSource);
    };

    recorder.builder->build(brokenSource);
    check(recorder.waitForResults(2));

    check(recorder.results[0].status == BuildStatus::failed);
    check(recorder.results[1].status == BuildStatus::succeeded);
    check(callAnswer(recorder.results[1].file) == 42);
};

auto tUtf8 = test("Build/longUtf8OutputArrivesInWholeLines") = []
{
    const auto message = std::string {"\xc3\xa9\xe6\x97\xa5\xf0\x9f\x98\x80"};
    constexpr auto warnings = 500;

    auto folders = Folders {};
    auto recorder = Recorder {folders};
    auto everyPartEndsALine = true;

    recorder.builder->onOutput = [&](std::string_view lines)
    {
        everyPartEndsALine = everyPartEndsALine && lines.ends_with('\n');
        recorder.output += lines;
    };

    auto source = answerSource;

    for (auto i = 0; i < warnings; ++i)
        source += "#warning <" + message + ">\n";

    check(recorder.build(source).status == BuildStatus::succeeded);
    check(everyPartEndsALine);

    auto found = 0;
    const auto expected = "warning: <" + message + ">";

    for (auto at = recorder.output.find(expected); at != std::string::npos;
         at = recorder.output.find(expected, at + 1))
        ++found;

    check(found == warnings);
};
