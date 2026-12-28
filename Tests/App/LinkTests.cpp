#include "Workspace.h"

#include <NanoTest/NanoTest.h>

using namespace nano;
using namespace eacp;

namespace
{
const auto answerSource = std::string {"extern \"C\" int answer() { return 42; }\n"};

const auto undefinedSource =
    std::string {"int missingFunction();\n"
                 "int main() { return missingFunction(); }\n"};

#ifdef __APPLE__
constexpr auto* lldName = "ld64.lld";
constexpr auto* ldSharedOption = "-dylib";

// ld64.lld takes neither from its input files.
const auto ldTarget = Vector<std::string> {
    "-arch", "arm64", "-platform_version", "macos", "11.0", "11.0"};
#else
constexpr auto* lldName = "ld.lld";
constexpr auto* ldSharedOption = "-shared";
const auto ldTarget = Vector<std::string> {};
#endif

Processes::ProcessResult runLd(const Workspace& workspace,
                               const Vector<std::string>& arguments)
{
    auto all = Vector<std::string> {"ld"};

    for (const auto& argument: ldTarget)
        all.add(argument);

    for (const auto& argument: arguments)
        all.add(argument);

    return workspace.run(all);
}
} // namespace

auto tSharedLibrary = test("Link/oneCommandBuildsALoadableSharedLibrary") = []
{
    auto workspace = Workspace {};
    workspace.write("answer.cpp", answerSource);

    auto result =
        workspace.run({"c++", "-shared", "answer.cpp", "-o", "libanswer.so"});

    check(succeeded(result));
    check(result.errorOutput.empty());
    check(callAnswer(workspace.path("libanswer.so")) == 42);
    check(workspace.temporariesAreGone());
};

auto tExecutable = test("Link/twoSourcesBuildARunnableProgram") = []
{
    auto workspace = Workspace {};
    workspace.write("join.cpp",
                    "#include <string>\n"
                    "#include <vector>\n"
                    "std::string join(const std::vector<std::string>& words)\n"
                    "{\n"
                    "    auto text = std::string {};\n"
                    "    for (const auto& word: words)\n"
                    "        text += word + ';';\n"
                    "    return text;\n"
                    "}\n");
    workspace.write("main.cpp",
                    "#include <iostream>\n"
                    "#include <string>\n"
                    "#include <vector>\n"
                    "std::string join(const std::vector<std::string>& words);\n"
                    "int main()\n"
                    "{\n"
                    "    std::cout << join({\"one\", \"two\"});\n"
                    "    return 7;\n"
                    "}\n");

    auto built = workspace.run(
        {"c++", "-std=c++20", "main.cpp", "join.cpp", "-o", "program"});

    check(succeeded(built));
    check(workspace.temporariesAreGone());

    auto ran = workspace.runProgram(workspace.path("program").str());

    check(ran.exited);
    check(ran.exitCode == 7);
    check(ran.output == "one;two;");
};

auto tCProgram = test("Link/ccBuildsARunnableProgram") = []
{
    auto workspace = Workspace {};
    workspace.write("main.c",
                    "#include <stdio.h>\n"
                    "int main(void) { return puts(\"hello\") < 0; }\n");

    check(succeeded(workspace.run({"cc", "main.c", "-o", "program"})));

    auto ran = workspace.runProgram(workspace.path("program").str());

    check(succeeded(ran));
    check(ran.output == "hello\n");
};

auto tObject = test("Link/separatelyCompiledObjectLinks") = []
{
    auto workspace = Workspace {};
    workspace.write("answer.cpp", answerSource);

    check(succeeded(
        workspace.run({"c++", "-fPIC", "-c", "answer.cpp", "-o", "answer.o"})));
    check(succeeded(
        workspace.run({"c++", "-shared", "answer.o", "-o", "libanswer.so"})));

    check(callAnswer(workspace.path("libanswer.so")) == 42);
    check(workspace.hasObject("answer.o"));
};

auto tLd = test("Link/ldLinksAnObjectDirectly") = []
{
    auto workspace = Workspace {};
    workspace.write("answer.cpp", answerSource);

    check(succeeded(
        workspace.run({"c++", "-fPIC", "-c", "answer.cpp", "-o", "answer.o"})));
    check(succeeded(
        runLd(workspace, {ldSharedOption, "answer.o", "-o", "libanswer.so"})));

    check(callAnswer(workspace.path("libanswer.so")) == 42);
};

auto tLdFails = test("Link/ldReportsAMissingInput") = []
{
    auto workspace = Workspace {};

    auto result = runLd(workspace, {"absent.o", "-o", "program"});

    check(failed(result));
    check(contains(result.errorOutput, "absent.o"));
};

auto tLdFormat = test("Link/ldRejectsOtherFormats") = []
{
    auto workspace = Workspace {};

#ifdef __APPLE__
    workspace.write("main.c", "int main(void) { return 0; }\n");
    check(succeeded(workspace.run(
        {"cc", "--target=aarch64-linux-gnu", "-c", "main.c", "-o", "main.o"})));

    auto result = runLd(workspace, {"main.o", "-o", "program"});

    check(contains(result.errorOutput, "main.o: unhandled file type"));
    check(!Files::exists(workspace.path("program")));
#else
    auto result = workspace.run({"ld", "-m", "arm64pe", "main.o"});

    check(contains(result.errorOutput, "only ELF output is supported"));
#endif

    check(failed(result));
};

auto tUndefined = test("Link/undefinedSymbolIsNamed") = []
{
    auto workspace = Workspace {};
    workspace.write("main.cpp", undefinedSource);

    auto result = workspace.run({"c++", "main.cpp", "-o", "program"});

    check(failed(result));
    check(contains(result.errorOutput, lldName));
    check(contains(result.errorOutput, "undefined symbol: missingFunction()"));
    check(!Files::exists(workspace.path("program")));
    check(workspace.temporariesAreGone());
};

auto tFatal = test("Link/fatalLinkerErrorCleansUp") = []
{
    auto workspace = Workspace {};
    workspace.write("main.cpp", "int main() {}\n");
    workspace.write("broken.a", "!<arch>\nnot an archive");

    auto result = workspace.run({"c++", "main.cpp", "broken.a", "-o", "program"});

    check(failed(result));
    check(contains(result.errorOutput, "broken.a"));
    check(!Files::exists(workspace.path("program")));
    check(workspace.temporariesAreGone());
};

auto tCompileError = test("Link/compileErrorStopsTheLink") = []
{
    auto workspace = Workspace {};
    workspace.write("main.cpp", "int main() {}\n");
    workspace.write("broken.cpp", "int broken = missing;\n");

    auto result = workspace.run({"c++", "main.cpp", "broken.cpp", "-o", "program"});

    check(failed(result));
    check(contains(result.errorOutput, "broken.cpp:1:"));
    check(!contains(result.errorOutput, lldName));
    check(!Files::exists(workspace.path("program")));
    check(workspace.temporariesAreGone());
};

auto tLldByName = test("Link/lldCanBeAskedForByName") = []
{
    auto workspace = Workspace {};
    workspace.write("answer.cpp", answerSource);

    auto result = workspace.run(
        {"c++", "-fuse-ld=lld", "-shared", "answer.cpp", "-o", "libanswer.so"});

    check(succeeded(result));
    check(result.errorOutput.empty());
    check(callAnswer(workspace.path("libanswer.so")) == 42);
};

auto tOtherLinker = test("Link/askingForAnotherLinkerFails") = []
{
    auto workspace = Workspace {};
    workspace.write("main.cpp", "int main() {}\n");

    for (const auto* option:
         {"-fuse-ld=bfd", "-fuse-ld=absent", "--ld-path=/bin/sh"})
    {
        auto result = workspace.run({"c++", option, "main.cpp", "-o", "program"});

        check(failed(result));
        check(contains(result.errorOutput,
                       "'" + std::string {option} + "' is not supported"));
        check(!Files::exists(workspace.path("program")));
    }
};

auto tStaticLibrary = test("Link/jobsForOtherProgramsAreRejected") = []
{
    auto workspace = Workspace {};
    workspace.write("answer.cpp", answerSource);

    auto result = workspace.run(
        {"c++", "--emit-static-lib", "answer.cpp", "-o", "libanswer.a"});

    check(failed(result));
    check(contains(result.errorOutput, "needs the external program"));
    check(!Files::exists(workspace.path("libanswer.a")));
};

auto tOtherSystem = test("Link/linkingForAnotherSystemIsRejected") = []
{
#ifdef __APPLE__
    constexpr auto* target = "--target=aarch64-linux-gnu";
#else
    constexpr auto* target = "--target=arm64-apple-macosx11.0";
#endif

    auto workspace = Workspace {};
    workspace.write("main.c", "int main(void) { return 0; }\n");

    auto result = workspace.run({"cc", target, "main.c", "-o", "program"});

    check(failed(result));
    check(contains(result.errorOutput, "linking for '"));
    check(contains(result.errorOutput, "' is not supported"));
    check(!Files::exists(workspace.path("program")));
};

#ifdef __APPLE__
namespace
{
std::string readDebugInformation(const Workspace& workspace,
                                 const std::string& linkedFile)
{
    auto path =
        workspace.path(linkedFile + ".dSYM/Contents/Resources/DWARF/" + linkedFile);

    return Files::isFile(path) ? Files::readFile(path) : std::string {};
}
} // namespace

auto tDebugProgram = test("Link/debugInformationOfAProgramOutlivesItsObjects") = []
{
    auto workspace = Workspace {};
    workspace.write("debugged.cpp",
                    "struct OnlyInDebugInformation { int value; };\n"
                    "int main()\n"
                    "{\n"
                    "    auto local = OnlyInDebugInformation {7};\n"
                    "    return local.value;\n"
                    "}\n");

    auto built = workspace.run({"c++", "-g", "debugged.cpp", "-o", "program"});

    check(succeeded(built));
    check(built.errorOutput.empty());
    check(workspace.temporariesAreGone());
    check(workspace.runProgram(workspace.path("program").str()).exitCode == 7);

    auto information = readDebugInformation(workspace, "program");

    check(contains(information, "debugged.cpp"));
    check(contains(information, "OnlyInDebugInformation"));
};

auto tDebugLibrary = test("Link/debugInformationOfASharedLibraryIsKept") = []
{
    auto workspace = Workspace {};
    workspace.write("answer.cpp", answerSource);

    auto built =
        workspace.run({"c++", "-g", "-shared", "answer.cpp", "-o", "libanswer.so"});

    check(succeeded(built));
    check(built.errorOutput.empty());
    check(workspace.temporariesAreGone());
    check(callAnswer(workspace.path("libanswer.so")) == 42);
    check(contains(readDebugInformation(workspace, "libanswer.so"), "answer.cpp"));
};

auto tDebugLinkFails = test("Link/failedLinkWithDebugInformationIsReported") = []
{
    auto workspace = Workspace {};
    workspace.write("main.cpp", undefinedSource);

    auto result = workspace.run({"c++", "-g", "main.cpp", "-o", "program"});

    check(failed(result));
    check(contains(result.errorOutput, "undefined symbol: missingFunction()"));
    check(!contains(result.errorOutput, "program.dSYM"));
    check(!Files::exists(workspace.path("program")));
    check(!Files::exists(workspace.path("program.dSYM")));
    check(workspace.temporariesAreGone());
};

auto tSeveralArchitectures = test("Link/severalArchitecturesAreRejected") = []
{
    auto workspace = Workspace {};
    workspace.write("main.c", "int main(void) { return 0; }\n");

    auto result = workspace.run({"cc",
                                 "-g",
                                 "-arch",
                                 "arm64",
                                 "-arch",
                                 "x86_64",
                                 "main.c",
                                 "-o",
                                 "program"});

    check(failed(result));
    check(contains(result.errorOutput, "needs the external program"));
    check(contains(result.errorOutput, "lipo"));
    check(!Files::exists(workspace.path("program")));
};
#endif
