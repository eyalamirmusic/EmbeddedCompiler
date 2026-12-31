#include "PluginFolder.h"

#include <EmbeddedCompiler/HotReload/PluginTarget.h>

using namespace nano;
using namespace eacp;
using namespace EmbeddedCompiler;

auto tHeader = test("HotReload/precompiledHeaderFollowsEdits") = []
{
    const auto settings = getPluginSettings();
    const auto& source = settings.watchedFiles[0];
    const auto& value = settings.watchedFiles[1];
    const auto& header = settings.watchedFiles[2];

    Files::createDirectories(value.parentDirectory());
    Files::writeFile(value, "#define VALUE \"A\"\n");
    Files::writeFile(header,
                     "#include <Value.h>\n"
                     "constexpr auto message = PREFIX VALUE;\n");
    Files::writeFile(source,
                     "#include <EmbeddedCompiler/Plugin/Plugin.h>\n"
                     "std::string getMessage() { return message; }\n"
                     "EMBEDDED_COMPILER_PLUGIN_TEXT(getMessage)\n");

    auto plugin = ReloadablePlugin {settings};
    const auto shows = [&](const std::string& text)
    {
        return waitUntil([&] { return plugin.callText("getMessage").text == text; });
    };

    check(shows("value A"));

    Files::writeFile(
        source,
        "#include <EmbeddedCompiler/Plugin/Plugin.h>\n"
        "std::string getMessage() { return std::string {message} + '!'; }\n"
        "EMBEDDED_COMPILER_PLUGIN_TEXT(getMessage)\n");
    check(shows("value A!"));

    Files::writeFile(value, "#define VALUE \"B\"\n");
    check(shows("value B!"));

    Files::writeFile(header, "#error broken header\n");
    check(waitForState(plugin, ReloadablePlugin::State::BuildFailed));
    check(contains(plugin.getError(), "broken header"));
    check(plugin.callText("getMessage").text == "value B!");

    Files::writeFile(header,
                     "#include <Value.h>\nconstexpr auto message = VALUE;\n");
    check(shows("B!"));
    check(plugin.getError().empty());
};
