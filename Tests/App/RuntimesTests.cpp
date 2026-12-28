#include "Workspace.h"

#include <eacp/Core/Plugins/DynamicLibrary.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <sstream>

using namespace nano;
using namespace eacp;

namespace
{
const auto throwingSource =
    std::string {"#include <stdexcept>\n"
                 "#include <string>\n"
                 "#include <vector>\n"
                 "static int parse(const std::string& text)\n"
                 "{\n"
                 "    if (text.empty())\n"
                 "        throw std::runtime_error {\"nothing to parse\"};\n"
                 "    return std::stoi(text);\n"
                 "}\n"
                 "extern \"C\" int answer()\n"
                 "{\n"
                 "    auto words = std::vector<std::string> {\"30\", \"12\", \"\"};\n"
                 "    auto sum = 0;\n"
                 "    try\n"
                 "    {\n"
                 "        for (const auto& word: words)\n"
                 "            sum += parse(word);\n"
                 "    }\n"
                 "    catch (const std::exception& error)\n"
                 "    {\n"
                 "        if (error.what() == std::string {\"nothing to parse\"})\n"
                 "            return sum;\n"
                 "    }\n"
                 "    return 0;\n"
                 "}\n"};

const auto printingSource =
    throwingSource
    + "#include <iostream>\n"
      "int main() { std::cout << std::string {\"answer \"} << answer(); }\n";

std::string neededLibraries(const Workspace& workspace, const std::string& name)
{
    auto result = workspace.runProgram(READELF, {"--dynamic", "--wide", name});
    check(succeeded(result));

    auto needed = std::string {};
    auto lines = std::istringstream {result.output};

    for (auto line = std::string {}; std::getline(lines, line);)
        if (contains(line, "(NEEDED)"))
            needed += line + '\n';

    return needed;
}

void checkNeedsNoCppLibrary(const Workspace& workspace, const std::string& name)
{
    auto needed = neededLibraries(workspace, name);

    check(contains(needed, "libc.so"));

    for (const auto* library: {"libstdc++", "libc++", "libunwind", "libgcc_s"})
        check(!contains(needed, library));
}

Vector<std::string> exportedSymbols(const Workspace& workspace,
                                    const std::string& name)
{
    auto result = workspace.runProgram(READELF, {"--dyn-syms", "--wide", name});
    check(succeeded(result));

    auto symbols = Vector<std::string> {};
    auto lines = std::istringstream {result.output};

    for (auto line = std::string {}; std::getline(lines, line);)
    {
        auto fields = std::istringstream {line};
        std::string number, value, size, type, binding, visibility, section, symbol;

        fields >> number >> value >> size >> type >> binding >> visibility
            >> section >> symbol;

        if (!symbol.empty() && number != "Num:" && section != "UND")
            symbols.add(symbol);
    }

    return symbols;
}

// Builds the printing program with the options, checks what it prints, and returns
// the libraries it needs.
std::string librariesOfProgramBuiltWith(const Vector<std::string>& options)
{
    auto workspace = Workspace {};
    workspace.write("main.cpp", printingSource);

    auto arguments = Vector<std::string> {"c++", "main.cpp", "-o", "program"};

    for (const auto& option: options)
        arguments.add(option);

    auto built = workspace.run(arguments);

    check(succeeded(built));
    check(built.errorOutput.empty());

    auto ran = workspace.runProgram(workspace.path("program").str());

    check(succeeded(ran));
    check(ran.output == "answer 42");

    return neededLibraries(workspace, "program");
}
} // namespace

auto tSharedRuntimes = test("Runtimes/sharedLibraryCarriesItsOwnCppLibrary") = []
{
    auto workspace = Workspace {};
    workspace.write("answer.cpp", throwingSource);

    auto result =
        workspace.run({"c++", "-shared", "answer.cpp", "-o", "libanswer.so"});

    check(succeeded(result));
    check(result.errorOutput.empty());

    auto library = Plugins::DynamicLibrary {workspace.path("libanswer.so")};
    auto answer = library.findFunction<int (*)()>("answer");

    check(answer != nullptr && answer() == 42);

    checkNeedsNoCppLibrary(workspace, "libanswer.so");
};

// The library's own symbols stay hidden. Its templates are compiled into the user's
// object, whose symbols are visible, so those are exported from the private
// namespace.
auto tExports = test("Runtimes/sharedLibraryExportsNoUsualCppLibraryNames") = []
{
    auto workspace = Workspace {};
    workspace.write("answer.cpp", throwingSource);

    check(succeeded(
        workspace.run({"c++", "-shared", "answer.cpp", "-o", "libanswer.so"})));

    auto exported = exportedSymbols(workspace, "libanswer.so");

    check(std::find(exported.begin(), exported.end(), "answer") != exported.end());

    for (const auto& symbol: exported)
        check(symbol == "answer" || contains(symbol, "19__embedded_compiler"));
};

auto tProgram = test("Runtimes/programCarriesItsOwnCppLibrary") = []
{
    auto workspace = Workspace {};
    workspace.write("main.cpp", printingSource);

    auto built = workspace.run({"c++", "main.cpp", "-o", "program"});

    check(succeeded(built));
    check(built.errorOutput.empty());

    auto ran = workspace.runProgram(workspace.path("program").str());

    check(succeeded(ran));
    check(ran.output == "answer 42");

    checkNeedsNoCppLibrary(workspace, "program");
};

auto tCRuntimes = test("Runtimes/cProgramNeedsNoCppLibrary") = []
{
    auto workspace = Workspace {};
    workspace.write("main.c",
                    "#include <stdio.h>\n"
                    "int main(void) { return puts(\"hello\") < 0; }\n");

    auto built = workspace.run({"cc", "main.c", "-o", "program"});

    check(succeeded(built));
    check(built.errorOutput.empty());

    checkNeedsNoCppLibrary(workspace, "program");

    auto planned = workspace.run({"cc", "-###", "main.c", "-o", "program"});

    check(contains(planned.errorOutput, "libclang_rt.builtins"));
    check(!contains(planned.errorOutput, "-lc++"));
};

auto tSystem = test("Runtimes/systemToolchainUsesLibstdcxx") = []
{
    for (const auto& options:
         {Vector<std::string> {"--system-toolchain"},
          Vector<std::string> {"-O1", "--system-toolchain", "-stdlib=libstdc++"}})
    {
        auto needed = librariesOfProgramBuiltWith(options);

        check(contains(needed, "libstdc++"));
        check(contains(needed, "libgcc_s"));
    }
};

auto tSystemLibcxx = test("Runtimes/systemToolchainCanUseTheShippedLibcxx") = []
{
    auto needed =
        librariesOfProgramBuiltWith({"--system-toolchain", "-stdlib=libc++"});

    check(contains(needed, "libgcc_s"));
    check(!contains(needed, "libstdc++"));
};

// A vtable and std::function need relocations that only position-independent code
// may have in a shared library.
auto tPic = test("Runtimes/sharedLibraryNeedsNoPicOption") = []
{
    const auto source =
        std::string {"#include <functional>\n"
                     "struct Base { virtual ~Base() = default;\n"
                     "              virtual int get() const { return 40; } };\n"
                     "struct Derived : Base { int get() const override; };\n"
                     "int Derived::get() const { return Base::get() + 1; }\n"
                     "int counter = 1;\n"
                     "std::function<int(const Base&)> call = [](const Base& base)\n"
                     "{ return base.get() + counter; };\n"
                     "extern \"C\" int answer() { return call(Derived {}); }\n"};

    for (const auto& option: {"-O0", "-O2", "--system-toolchain"})
    {
        auto workspace = Workspace {};
        workspace.write("answer.cpp", source);

        auto result = workspace.run(
            {"c++", "-shared", option, "answer.cpp", "-o", "libanswer.so"});

        check(succeeded(result));
        check(result.errorOutput.empty());

        auto library = Plugins::DynamicLibrary {workspace.path("libanswer.so")};
        auto answer = library.findFunction<int (*)()>("answer");

        check(answer != nullptr && answer() == 42);
    }
};

auto tOwnPic = test("Runtimes/picOptionOfTheUserIsKept") = []
{
    auto workspace = Workspace {};
    workspace.write("answer.cpp", "extern \"C\" int answer() { return 42; }\n");

    auto planned = [&](const std::string& option)
    {
        return workspace.run({"c++", "-###", "-shared", option, "answer.cpp"})
            .errorOutput;
    };

    check(contains(planned("-O2"), "\"-mrelocation-model\" \"pic\""));
    check(!contains(planned("-O2"), "\"-pic-is-pie\""));
    check(contains(planned("-fPIE"), "\"-pic-is-pie\""));
    check(contains(planned("-fno-pic"), "\"-mrelocation-model\" \"static\""));
};

auto tDisabled = test("Runtimes/standardLibraryCanBeTurnedOff") = []
{
    auto workspace = Workspace {};
    workspace.write("main.cpp", printingSource);
    workspace.write("plain.cpp", "extern \"C\" int answer() { return 42; }\n");

    auto noHeaders = workspace.run({"c++", "-nostdinc++", "-c", "main.cpp"});

    check(failed(noHeaders));
    check(contains(noHeaders.errorOutput, "'stdexcept' file not found"));

    for (const auto* option: {"-nostdlib++", "-nostdlib", "-nodefaultlibs"})
    {
        auto unresolved = workspace.run({"c++", option, "main.cpp"});

        check(failed(unresolved));
        check(contains(unresolved.errorOutput, "undefined symbol"));

        auto plain = workspace.run(
            {"c++", option, "-shared", "plain.cpp", "-o", "libplain.so"});

        check(succeeded(plain));
        check(plain.errorOutput.empty());
    }
};

auto tQuiet = test("Runtimes/defaultsGiveNoUnusedArgumentWarnings") = []
{
    auto workspace = Workspace {};
    workspace.write("main.c", "int main(void) { return 0; }\n");

    for (const auto* language: {"cc", "c++"})
    {
        auto result = workspace.run(
            {language, "-Werror", "-Wall", "-x", "c", "-c", "main.c"});

        check(succeeded(result));
        check(result.errorOutput.empty());
    }
};
