#include "PluginFolder.h"

#include <EmbeddedCompiler/HotReload/PluginTarget.h>
#include <EmbeddedCompiler/HotReload/SourceFolder.h>

#include <map>
#include <utility>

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
    const auto root = TemporaryFile {};
    auto base = getPluginSettings();
    base.cacheDirectory = root.path() / "cache";
    check(base.watchedFiles.empty());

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

    // The cache has a list for each object file, and writes it when it has compiled one.
    auto lists = std::map<std::string, std::filesystem::file_time_type> {};

    const auto countCompiled = [&]
    {
        auto count = 0;

        for (const auto& file:
             std::filesystem::directory_iterator {base.cacheDirectory.str()})
        {
            const auto path = file.path().string();
            const auto isObjectList =
                file.path().extension() == ".txt"
                && Files::readFile(path).find(".o\n") != std::string::npos;

            if (isObjectList
                && std::exchange(lists[path], file.last_write_time())
                       != file.last_write_time())
                ++count;
        }

        return count;
    };

    auto plugin = ReloadablePlugin {addSourceFolder(base, scan)};
    check(waitForText(plugin, "first end"));
    check(countCompiled() == 2);

    // Both files include it.
    writeHeader("second ");
    check(waitForText(plugin, "second end"));
    check(plugin.getGeneration() == 2);
    check(countCompiled() == 2);

    // The other file is not compiled again.
    Files::writeFile(folder / "sub folder" / "message.cpp",
                     "#include <sub folder/Message.h>\n"
                     "std::string getEnd() { return \"finish\"; }\n");
    check(waitForText(plugin, "second finish"));
    check(countCompiled() == 1);
};
