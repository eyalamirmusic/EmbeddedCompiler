#include "PluginFolder.h"

#include <EmbeddedCompiler/HotReload/PluginTarget.h>

#include <eacp/Core/Plugins/DynamicLibrary.h>
#include <eacp/Core/Process/Process.h>
#include <eacp/Core/Utils/Format.h>
#include <eacp/Core/Utils/Strings.h>

#include <Miro/JSON/Json.h>

using namespace nano;
using namespace eacp;
using namespace EmbeddedCompiler;

namespace
{
void writePlugin(const FilePath& source, const std::string& expression)
{
    Files::writeFile(
        source,
        "#include <EmbeddedCompiler/Plugin/Plugin.h>\n"
        "#include <eacp/Core/Utils/Format.h>\n"
        "#include <Miro/JSON/Json.h>\n"
        "#include <memory>\n"
        "#include <stdexcept>\n"
        "using namespace eacp;\n"
        "std::string catchError(auto&& function)\n"
        "{\n"
        "    try { function(); }\n"
        "    catch (const Miro::Json::ParseError&) { return \"parse\"; }\n"
        "    catch (const std::exception& e) { return e.what(); }\n"
        "    return \"nothing\";\n"
        "}\n"
        "std::string getMessage() { return "
            + expression
            + "; }\n"
              "std::string getShared()\n"
              "{ return *std::make_shared<std::string>(\"shared\"); }\n"
              "EMBEDDED_COMPILER_PLUGIN_TEXT(getMessage)\n"
              "EMBEDDED_COMPILER_PLUGIN_TEXT(getShared)\n");
}

bool waitForMessage(ReloadablePlugin& plugin, const std::string& text)
{
    return waitUntil([&] { return plugin.callText("getMessage").text == text; });
}

#ifdef _WIN32
constexpr auto moduleName = "Plugin.dll";
constexpr auto archiveEnd = std::string_view {".lib\""};

void checkSymbols(const FilePath& module)
{
    const auto library = Plugins::DynamicLibrary {module};
    const auto exported = library.getFunctionNames();
    check(exported.size() == 2);
    check(exported[0] == "embeddedCompilerText_getMessage");
    check(exported[1] == "embeddedCompilerText_getShared");

    // The DLLs that it imports from. The app's C runtime is the release one.
    const auto content = Files::readFile(module);
    check(contains(content, "VCRUNTIME140.dll"));
    check(!contains(content, "VCRUNTIME140D.dll"));
    check(!contains(content, "EacpPluginTests.exe"));
}
#else
constexpr auto moduleName = "Plugin.so";
constexpr auto archiveEnd = std::string_view {".a\""};

std::string listSymbols(const FilePath& module, Vector<std::string> arguments)
{
    arguments.push_back(module.str());

    const auto result = Processes::run("/usr/bin/nm", arguments);
    check(result.launched);
    check(result.errorOutput.empty());

    return result.output;
}

void checkSymbols(const FilePath& module)
{
#ifdef __APPLE__
    const auto exported = listSymbols(module, {"-gUj"});
    const auto imported = listSymbols(module, {"-guj"});
    const auto prefix = std::string {"_"};
#else
    const auto exported = listSymbols(module, {"-D", "--defined-only", "-j"});
    const auto imported = listSymbols(module, {"-D", "--undefined-only", "-j"});
    const auto prefix = std::string {};

    // Only macOS has the C++ library in the system.
    for (const auto* cppName: {"_Z", "__cxa_throw", "__gxx_personality", "_Unwind_"})
        check(!contains(imported, cppName));
#endif

    check(exported
          == prefix + "embeddedCompilerText_getMessage\n" + prefix
                 + "embeddedCompilerText_getShared\n");
    check(!imported.empty());
    check(!contains(imported, "eacp"));
}
#endif

// The static libraries that CMake names in the plugin's arguments, one quoted argument on
// each line.
Vector<FilePath> getPluginArchives()
{
    auto archives = Vector<FilePath> {};
    const auto arguments = Files::readFile(PLUGIN_ARGUMENTS_FILE);

    Strings::forEachLine(arguments,
                         [&](std::string_view line)
                         {
                             if (line.starts_with('"') && line.ends_with(archiveEnd))
                                 archives.push_back(line.substr(1, line.size() - 2));
                         });

    return archives;
}

// Counts the archive's members, which must all be machine code. A build with link-time
// optimisation has bitcode instead, which only the compiler that wrote it can link.
int checkNativeMembers(const FilePath& archive)
{
    constexpr auto headerSize = std::size_t {60};
#ifdef __APPLE__
    constexpr auto objectStart = std::string_view {"\xCF\xFA\xED\xFE"};
#elif defined(_WIN32)
    // The machine type of x64. Microsoft's compiler starts its own format with zeros.
    constexpr auto objectStart = std::string_view {"\x64\x86"};
#else
    constexpr auto objectStart = std::string_view {"\177ELF"};
#endif

    const auto content = Files::readFile(archive);
    const auto text = std::string_view {content};
    check(text.starts_with("!<arch>\n"));

    auto members = 0;

    for (auto start = std::size_t {8}; start + headerSize <= text.size();)
    {
        const auto header = text.substr(start, headerSize);
        const auto size = std::stoul(std::string {header.substr(48, 10)});
        auto name = header.substr(0, 16);
        auto data = text.substr(start + headerSize, size);

        // Apple's ar puts a long name before the data.
        if (name.starts_with("#1/"))
        {
            const auto length = std::stoul(std::string {name.substr(3)});
            name = data.substr(0, length);
            data = data.substr(length);
        }

        const auto isIndex = name.starts_with("__.SYMDEF") || name.starts_with("/ ")
                             || name.starts_with("// ")
                             || name.starts_with("/SYM64/")
                             || name.starts_with("/<");

        if (!isIndex)
        {
            check(data.starts_with(objectStart));
            ++members;
        }

        start += headerSize + size + size % 2;
    }

    return members;
}

std::string catchParseError()
{
    try
    {
        Miro::Json::parse("{");
    }
    catch (const Miro::Json::ParseError&)
    {
        return "parse";
    }

    return "nothing";
}

FilePath buildPlugin(const PluginSettings& settings, const FilePath& folder)
{
    const auto module = folder / moduleName;
    const auto result = Processes::run(settings.compiler.str(),
                                       {"c++",
                                        "-shared",
                                        "-fvisibility=hidden",
                                        settings.arguments[0],
                                        "-o",
                                        module.str()});

    check(result.launched);
    check(result.output + result.errorOutput == "");
    check(Files::isFile(module));

    return module;
}
} // namespace

// The app's own archives have bitcode only in the Release configuration. Comparing the
// paths also finds a plugin that links with them in the others. Windows is where it does,
// and there they are native in all configurations.
auto tEacpArchives = test("EacpPlugin/linksWithNativeArchives") = []
{
    const auto archives = getPluginArchives();
    check(!archives.empty());

    for (const auto& archive: archives)
    {
#ifndef _WIN32
        check(archive.str() != APP_EACP_ARCHIVE);
#endif
        check(checkNativeMembers(archive) > 0);
    }
};

// One test, for the source that CMake names is a single file.
auto tEacpPlugin = test("EacpPlugin/usesItsOwnCopyOfEacp") = []
{
    const auto cache = TemporaryFile {};
    auto settings = getPluginSettings();
    settings.cacheDirectory = cache.path();
    const auto& source = settings.watchedFiles[0];

    writePlugin(source, "Strings::format(\"{} is {:.2f}\", \"pi\", 3.14159)");

    auto plugin = ReloadablePlugin {settings};
    check(waitForMessage(plugin, "pi is 3.14"));
    check(plugin.callText("getShared").text == "shared");
    check(Strings::format("{} is {:.3f}", "pi", 3.14159) == "pi is 3.142");

    writePlugin(source, "Strings::join(Strings::split(\"a b c\", ' '), \"+\")");
    check(waitForMessage(plugin, "a+b+c"));
    check(plugin.getGeneration() == 2);
    check(plugin.callText("getShared").text == "shared");
    check(Strings::join(Strings::split("d e", ' '), "-") == "d-e");

    writePlugin(source, "Strings::missing()");
    check(waitForState(plugin, ReloadablePlugin::State::BuildFailed));
    check(contains(plugin.getError(), "error: no member named 'missing'"));
    check(plugin.getGeneration() == 2);
    check(plugin.callText("getMessage").text == "a+b+c");
    writePlugin(source, "Strings::join(Strings::split(\"a b\", ' '), \"+\")");
    check(waitForMessage(plugin, "a+b"));

    const auto folder = TemporaryFile {};
    Files::createDirectories(folder.path());

    checkSymbols(buildPlugin(settings, folder.path()));

    // Thrown by the plugin, inside its copy of eacp's libraries, and to the host's call.
    writePlugin(source,
                "catchError([] { throw std::runtime_error"
                " {Strings::format(\"thrown {}\", 1)}; }) + \", \""
                " + catchError([] { Miro::Json::parse(\"{\"); })");
    check(waitForMessage(plugin, "thrown 1, parse"));
    check(catchParseError() == "parse");

    writePlugin(
        source,
        "throw std::runtime_error {Strings::format(\"thrown {}\", 2)}, \"\"");
    check(waitForMessage(plugin, "thrown 2"));
    check(!plugin.callText("getMessage").succeeded);
    check(catchParseError() == "parse");
};
