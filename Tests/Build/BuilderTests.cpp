#include <EmbeddedCompiler/Build/Builder.h>
#include <EndlessSource/EndlessSource.h>

#include <eacp/Core/Plugins/DynamicLibrary.h>
#include <eacp/Core/Process/Process.h>
#include <eacp/Core/Threads/EventLoop.h>

#include <NanoTest/NanoTest.h>

#include <filesystem>

using namespace nano;
using namespace eacp;
using namespace EmbeddedCompiler;

namespace
{
constexpr auto enoughForAnyBuild = Time::MS {60'000};
constexpr auto enoughForStrayCallbacks = Time::MS {300};
constexpr auto promptly = 5'000.0;

#ifdef _WIN32
const auto answerSource =
    std::string {"extern \"C\" __declspec(dllexport) int answer() { return 42; }\n"};
#else
const auto answerSource = std::string {"extern \"C\" int answer() { return 42; }\n"};
#endif

const auto brokenSource = std::string {"int first;\nint second = missing;\n"};

bool contains(const std::string& text, const std::string& part)
{
    return text.find(part) != std::string::npos;
}

struct Folders
{
    Folders() { Files::createDirectories(builds); }

    bool hasNoBuilds() const { return std::filesystem::is_empty(builds.str()); }

    // Files of a kind that the builds have left in the cache.
    int countCached(const std::string& extension) const
    {
        auto count = 0;
        auto error = std::error_code {};

        for (const auto& file:
             std::filesystem::directory_iterator {cache.str(), error})
            if (file.path().extension() == extension)
                ++count;

        return count;
    }

    TemporaryFile root;
    FilePath builds = root.path() / "builds";
    FilePath cache = root.path() / "cache";
};

struct Recorder
{
    explicit Recorder(const Folders& folders)
    {
        auto settings = BuildSettings {};
        settings.compiler = EMBEDDED_COMPILER_APP;
        settings.temporaryDirectory = folders.builds;
        settings.cacheDirectory = folders.cache;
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

    void buildEndless(const EndlessSource& source)
    {
        builder->settings.arguments = source.arguments();
        builder->build(source.text());
    }

    bool startEndless(const EndlessSource& source)
    {
        buildEndless(source);

        return Threads::runEventLoopUntil(
            [&] { return contains(output, "started"); }, enoughForAnyBuild);
    }

    std::optional<Builder> builder;
    std::string output;
    std::string outputAtFinish;
    Vector<BuildResult> results;
};

// One that is slow to compile, for its headers.
std::string sourceWithHeaders(const std::string& answer)
{
#ifdef _WIN32
    const auto exported = std::string {"extern \"C\" __declspec(dllexport) "};
#else
    const auto exported = std::string {"extern \"C\" "};
#endif

    return "#include <functional>\n#include <iostream>\n#include <vector>\n"
           + exported + "int answer() { return std::vector<int> {" + answer
           + "}.front(); }\n";
}

int callAnswer(const FilePath& path)
{
    auto library = Plugins::DynamicLibrary {path};
    auto answer = library.findFunction<int (*)()>("answer");

    return answer == nullptr ? 0 : answer();
}

// A signal's number above 128, or an exception's code on Windows.
bool isFromACrash(int exitCode)
{
#ifdef _WIN32
    return exitCode < 0;
#else
    return exitCode > 128;
#endif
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
#if defined(__APPLE__)
    check(result.file.str().ends_with("/main.dylib"));
#elif defined(_WIN32)
    check(result.file.str().ends_with("/main.dll"));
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
#ifdef _WIN32
    check(result.file.str().ends_with("/main.exe"));
#else
    check(result.file.str().ends_with("/main"));
#endif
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

// The tests below rely on it to notice a compiler that was left running.
auto tEndless = test("Build/endlessSourceKnowsWhenItIsBeingCompiled") = []
{
    auto folders = Folders {};
    auto source = EndlessSource {folders.root.path()};
    auto recorder = Recorder {folders};
    check(!source.isBeingCompiled());

    recorder.buildEndless(source);
    check(Threads::runEventLoopUntil([&] { return source.isBeingCompiled(); },
                                     enoughForAnyBuild));

    recorder.builder.reset();
    check(!source.isBeingCompiled());
};

auto tCancel = test("Build/cancelEndsALongCompileAndLeavesNoFiles") = []
{
    auto folders = Folders {};
    auto source = EndlessSource {folders.root.path()};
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
    auto source = EndlessSource {folders.root.path()};
    auto recorder = Recorder {folders};
    recorder.builder->settings.timeout = Time::MS {1'000};

    recorder.buildEndless(source);
    check(recorder.waitForResults(1));

    check(recorder.results[0].status == BuildStatus::timedOut);
    check(!source.isBeingCompiled());
    check(folders.hasNoBuilds());
};

auto tOldTimeout = test("Build/timeoutOfAReplacedBuildSparesTheNext") = []
{
    auto folders = Folders {};
    auto source = EndlessSource {folders.root.path()};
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
    check(isFromACrash(crash.exitCode));
    check(folders.hasNoBuilds());

    const auto internalError =
        recorder.build("#pragma clang __debug llvm_fatal_error\n");

    check(internalError.status == BuildStatus::crashed);
    check(internalError.exitCode == 70);
    check(folders.hasNoBuilds());
};

// clang ends in an orderly way after its own crashes, unlike this one.
auto tKilled = test("Build/compilerEndedByABadAccessIsACrash") = []
{
    auto folders = Folders {};
    auto crashing = Recorder {folders};
    crashing.builder->settings.output = BuildOutput::executable;
    const auto program =
        crashing.build("int* volatile nowhere = nullptr;\n"
                       "int main() { *(volatile int*) nowhere = 1; }\n");
    check(program.status == BuildStatus::succeeded);

    auto recorder = Recorder {folders};
    recorder.builder->settings.compiler = program.file;
    const auto result = recorder.build(answerSource);

    check(result.status == BuildStatus::crashed);
    check(isFromACrash(result.exitCode));
#ifdef _WIN32
    check((unsigned) result.exitCode == 0xC0000005);
#endif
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
    auto source = EndlessSource {folders.root.path()};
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

auto tInUse = test("Build/succeedsWhileTheLatestLibraryIsLoaded") = []
{
    auto folders = Folders {};
    auto recorder = Recorder {folders};

    const auto first = recorder.build(answerSource).file;
    const auto loaded = Plugins::DynamicLibrary {first};
    check(loaded.isOpen());

    const auto second = recorder.build(answerSource);

    check(second.status == BuildStatus::succeeded);
    check(second.file != first);
    check(callAnswer(second.file) == 42);
    check(recorder.output.empty());
};

auto tDefaultCache = test("Build/cacheIsInTheUsersFolderUnlessGiven") = []
{
    const auto directory = BuildSettings {}.cacheDirectory;

    check(directory == getDefaultCacheDirectory());
    check(directory.isAbsolute());
    check(directory.str().ends_with("/EmbeddedCompiler/CompileCache"));
};

auto tCache = test("Build/editedSourceUsesTheCachedHeaders") = []
{
    auto folders = Folders {};
    auto recorder = Recorder {folders};

    check(callAnswer(recorder.build(sourceWithHeaders("1")).file) == 1);
    check(folders.countCached(".pch") == 1);
    check(folders.countCached(".o") == 1);

    check(callAnswer(recorder.build(sourceWithHeaders("2")).file) == 2);
    check(folders.countCached(".pch") == 1);
    check(folders.countCached(".o") == 2);

    // As after a restart of the app.
    auto next = Recorder {folders};
    check(callAnswer(next.build(sourceWithHeaders("1")).file) == 1);
    check(folders.countCached(".pch") == 1);
    check(folders.countCached(".o") == 2);
    check(recorder.output.empty());
    check(next.output.empty());
};

auto tNoCache = test("Build/noCacheIsWrittenWithoutAFolder") = []
{
    auto folders = Folders {};
    auto recorder = Recorder {folders};

    check(callAnswer(recorder.build(sourceWithHeaders("1")).file) == 1);

    recorder.builder->settings.cacheDirectory = {};
    check(callAnswer(recorder.build(sourceWithHeaders("2")).file) == 2);
    check(folders.countCached(".o") == 1);

    // The arguments are the user's, and win.
    recorder.builder->settings.cacheDirectory = folders.cache;
    recorder.builder->settings.arguments = {"--compile-cache="};
    check(callAnswer(recorder.build(sourceWithHeaders("3")).file) == 3);
    check(folders.countCached(".o") == 1);
};

auto tCancelledCache = test("Build/cancelledBuildsLeaveAUsableCache") = []
{
    auto folders = Folders {};
    auto recorder = Recorder {folders};

    // At different steps, whichever these are on this machine.
    for (const auto delay: {20, 100, 500, 1'500})
    {
        const auto count = (int) recorder.results.size() + 1;
        recorder.builder->build(sourceWithHeaders("1"));
        Threads::runEventLoopFor(Time::MS {delay});
        recorder.builder->cancel();
        check(recorder.waitForResults(count));
    }

    check(recorder.results[0].status == BuildStatus::cancelled);

    check(callAnswer(recorder.build(sourceWithHeaders("2")).file) == 2);
    check(callAnswer(recorder.build(sourceWithHeaders("3")).file) == 3);
    check(folders.countCached(".pch") == 1);
    check(recorder.output.empty());
};

auto tDestroy = test("Build/destroyingEndsTheBuildSilently") = []
{
    auto folders = Folders {};
    auto source = EndlessSource {folders.root.path()};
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
    auto source = EndlessSource {folders.root.path()};
    auto recorder = Recorder {folders};
    recorder.builder->onOutput = [&recorder](std::string_view)
    { recorder.builder.reset(); };

    recorder.buildEndless(source);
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
