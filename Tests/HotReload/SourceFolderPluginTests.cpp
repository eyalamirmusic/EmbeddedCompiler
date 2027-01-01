#include "PluginFolder.h"

#include <EmbeddedCompiler/HotReload/PluginTarget.h>
#include <EmbeddedCompiler/HotReload/SourceFolder.h>

using namespace nano;
using namespace eacp;
using namespace EmbeddedCompiler;

namespace
{
bool waitForText(ReloadablePlugin& plugin, const std::string& text)
{
    const auto shown =
        waitUntil([&] { return plugin.callText("getMessage").text == text; });

    if (!shown)
        LOG(plugin.describeState() + "\n" + plugin.getError());

    return shown;
}
} // namespace

// CMake names no sources for this plugin.
auto tFolder = test("SourceFolder/aWholeFolderIsOnePlugin") = []
{
    const auto base = getPluginSettings();
    check(base.watchedFiles.empty());

    const auto root = TemporaryFile {};
    const auto folder = root.path() / "a folder";

    // Both have the same name, and so would their object files.
    Files::writeFile(folder / "message.cpp",
                     "#include <EmbeddedCompiler/Plugin/Plugin.h>\n"
                     "#include \"sub folder/Message.h\"\n"
                     "std::string getMessage() { return PREFIX + getEnd(); }\n"
                     "EMBEDDED_COMPILER_PLUGIN_TEXT(getMessage)\n");
    Files::writeFile(folder / "sub folder" / "message.cpp",
                     "#include <sub folder/Message.h>\n"
                     "std::string getEnd() { return \"end\"; }\n");

    const auto writeHeader = [&](const std::string& prefix)
    {
        Files::writeFile(folder / "sub folder" / "Message.h",
                         "#pragma once\n#include <string>\n#define PREFIX \""
                             + prefix + "\"\nstd::string getEnd();\n");
    };

    writeHeader("first ");

    const auto scan = scanSourceFolder(folder);
    check(scan.error.empty());
    check(scan.sources.size() == 2);

    auto plugin = ReloadablePlugin {addSourceFolder(base, scan)};
    check(waitForText(plugin, "first end"));

    writeHeader("second ");
    check(waitForText(plugin, "second end"));
    check(plugin.getGeneration() == 2);
};
