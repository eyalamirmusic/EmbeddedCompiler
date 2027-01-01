#include "PluginFolder.h"

#include <EmbeddedCompiler/HotReload/PluginTarget.h>

using namespace nano;
using namespace EmbeddedCompiler;

auto tTarget = test("HotReload/cmakePassesThePluginsArgumentsOn") = []
{
    const auto cache = eacp::TemporaryFile {};
    auto settings = getPluginSettings();
    check(settings.cacheDirectory == getDefaultCacheDirectory());
    settings.cacheDirectory = cache.path();

    auto plugin = ReloadablePlugin {settings};

    check(settings.watchedFiles.size() == 2);
    check(eacp::Files::isFile(settings.watchedFiles[0]));
    check(eacp::Files::isFile(settings.watchedFiles[1]));

    check(waitForState(plugin, ReloadablePlugin::State::Loaded));
    check(plugin.getError().empty());

    check(plugin.callText("getDefinition").text == "a \"quoted\" text");
    check(plugin.callText("getHeaderText").text == "a header's text");
    check(plugin.callText("getLinkedText").text == "a library's text");
};
