#include "PluginFolder.h"

using namespace nano;
using namespace eacp;
using namespace EmbeddedCompiler;

using State = ReloadablePlugin::State;

namespace
{
bool waitForGeneration(const ReloadablePlugin& plugin, int generation)
{
    return waitUntil(
        [&]
        {
            return plugin.getGeneration() == generation
                   && plugin.getState() == State::Loaded;
        });
}

std::string getMessage(ReloadablePlugin& plugin)
{
    const auto result = plugin.callText("getMessage");
    check(result.succeeded);

    return result.text;
}

std::string getFailure(ReloadablePlugin& plugin, const std::string& function)
{
    const auto result = plugin.callText(function);
    check(!result.succeeded);

    return result.text;
}
} // namespace

auto tReload = test("HotReload/savingTheSourceReplacesTheText") = []
{
    auto folder = PluginFolder {};
    folder.writeMessage("\"A\"");

    auto plugin = ReloadablePlugin {folder.settings()};
    check(plugin.getState() == State::Building);
    check(getFailure(plugin, "getMessage") == "no plugin is loaded");

    check(waitForGeneration(plugin, 1));
    check(getMessage(plugin) == "A");

    folder.writeMessage("\"B\"");
    check(waitForGeneration(plugin, 2));
    check(getMessage(plugin) == "B");

    folder.writeMessage("missing");
    check(waitForState(plugin, State::BuildFailed));
    check(contains(plugin.getError(), "the plugin.cpp:3:"));
    check(contains(plugin.getError(), "error: use of undeclared identifier"));
    check(contains(plugin.describeState(), "build failed: "));
    check(getMessage(plugin) == "B");
    check(plugin.getGeneration() == 2);

    folder.writeMessage("\"C\"");
    check(waitForGeneration(plugin, 3));
    check(plugin.getError().empty());
    check(getMessage(plugin) == "C");
};

auto tCache = test("HotReload/editedSourceUsesTheCachedHeaders") = []
{
    auto folder = PluginFolder {};
    folder.writeMessage("\"A\"");

    {
        auto plugin = ReloadablePlugin {folder.settings()};
        check(waitForGeneration(plugin, 1));
        check(folder.countCached(".pch") == 1);
        check(folder.countCached(".o") == 1);

        folder.writeMessage("\"B\"");
        check(waitForGeneration(plugin, 2));
        check(getMessage(plugin) == "B");
        check(folder.countCached(".pch") == 1);
        check(folder.countCached(".o") == 2);
    }

    // As after a restart of the app.
    auto plugin = ReloadablePlugin {folder.settings()};
    check(waitForGeneration(plugin, 1));
    check(getMessage(plugin) == "B");
    check(folder.countCached(".pch") == 1);
    check(folder.countCached(".o") == 2);
};

auto tNoCache = test("HotReload/noCacheIsWrittenWithoutAFolder") = []
{
    auto folder = PluginFolder {};
    folder.writeMessage("\"A\"");

    {
        auto plugin = ReloadablePlugin {folder.settings()};
        check(waitForGeneration(plugin, 1));
        check(folder.countCached(".o") == 1);
    }

    auto settings = folder.settings();
    settings.cacheDirectory = {};
    folder.writeMessage("\"B\"");

    auto plugin = ReloadablePlugin {settings};
    check(waitForGeneration(plugin, 1));
    check(getMessage(plugin) == "B");
    check(folder.countCached(".o") == 1);
};

auto tStates = test("HotReload/everyStateIsAnnounced") = []
{
    auto folder = PluginFolder {};
    folder.writeMessage("\"A\"");

    auto plugin = ReloadablePlugin {folder.settings()};
    auto states = Vector<State> {};
    plugin.onStateChanged = [&] { states.push_back(plugin.getState()); };

    check(states.empty());
    check(waitForGeneration(plugin, 1));

    folder.writeMessage("missing");
    check(waitForState(plugin, State::BuildFailed));

    check(states.size() == 3);
    check(states[0] == State::Loaded);
    check(states[1] == State::Building);
    check(states[2] == State::BuildFailed);
};

auto tText = test("HotReload/anyTextArrivesUnchanged") = []
{
    const auto text = std::string {"\"\xc3\xa9\xe6\x97\xa5\xf0\x9f\x98\x80\"\n\\"};

    auto folder = PluginFolder {};
    folder.writeMessage("std::string {R\"(" + text + ")\"} + '\\0' + \"end\"");

    auto plugin = ReloadablePlugin {folder.settings()};
    check(waitForGeneration(plugin, 1));
    check(getMessage(plugin) == text + '\0' + "end");

    folder.writeMessage("{}");
    check(waitForGeneration(plugin, 2));
    check(getMessage(plugin).empty());
};

auto tThrows = test("HotReload/exceptionIsReportedAndNotFatal") = []
{
    auto folder = PluginFolder {};
    folder.writeFunction("throw std::runtime_error {\"no luck\"};");

    auto plugin = ReloadablePlugin {folder.settings()};
    check(waitForGeneration(plugin, 1));
    check(getFailure(plugin, "getMessage") == "no luck");
    check(getFailure(plugin, "getMessage") == "no luck");

    folder.writeFunction("throw 1;");
    check(waitForGeneration(plugin, 2));
    check(getFailure(plugin, "getMessage")
          == "it threw something other than a std::exception");

    folder.writeMessage("\"A\"");
    check(waitForGeneration(plugin, 3));
    check(getMessage(plugin) == "A");
};

auto tMissingFunction = test("HotReload/missingFunctionIsNamed") = []
{
    auto folder = PluginFolder {};
    folder.writeMessage("\"A\"");

    auto plugin = ReloadablePlugin {folder.settings()};
    check(waitForGeneration(plugin, 1));
    check(getFailure(plugin, "getOther")
          == "the plugin exports no function getOther");
};

auto tMissingCompiler = test("HotReload/missingCompilerIsReported") = []
{
    auto folder = PluginFolder {};
    folder.writeMessage("\"A\"");

    auto settings = folder.settings();
    settings.compiler = folder.root.path() / "absent";

    auto plugin = ReloadablePlugin {settings};
    check(waitForState(plugin, State::BuildFailed));
    check(!plugin.getError().empty());
};

#ifdef _WIN32
// The linker writes a PDB too, and Windows locks files that are in use.
auto tDebugInformation = test("HotReload/pluginWithDebugInformationReloads") = []
{
    auto folder = PluginFolder {};
    folder.writeMessage("\"A\"");

    auto settings = folder.settings();
    settings.arguments.push_back("-g");

    auto plugin = ReloadablePlugin {settings};
    check(waitForGeneration(plugin, 1));
    check(getMessage(plugin) == "A");

    folder.writeMessage("\"B\"");
    check(waitForGeneration(plugin, 2));
    check(getMessage(plugin) == "B");
};
#endif
