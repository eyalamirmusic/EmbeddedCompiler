#include "Workspace.h"

#include <eacp/Core/Plugins/DynamicLibrary.h>

#include <NanoTest/NanoTest.h>

using namespace nano;
using namespace eacp;

namespace
{
const auto answerSource = std::string {"extern \"C\" int answer() { return 42; }\n"};

const auto undefinedSource =
    std::string {"int missingFunction();\n"
                 "int main() { return missingFunction(); }\n"};

int callAnswer(const FilePath& path)
{
    auto library = Plugins::DynamicLibrary {path};
    auto answer = library.findFunction<int (*)()>("answer");

    return answer == nullptr ? 0 : answer();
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
        workspace.run({"ld", "-shared", "answer.o", "-o", "libanswer.so"})));

    check(callAnswer(workspace.path("libanswer.so")) == 42);
};

auto tLdFails = test("Link/ldReportsAMissingInput") = []
{
    auto workspace = Workspace {};

    auto result = workspace.run({"ld", "absent.o", "-o", "program"});

    check(failed(result));
    check(contains(result.errorOutput, "absent.o"));
};

auto tLdFormat = test("Link/ldRejectsOtherFormats") = []
{
    auto workspace = Workspace {};

    auto result = workspace.run({"ld", "-m", "arm64pe", "main.o"});

    check(failed(result));
    check(contains(result.errorOutput, "only ELF output is supported"));
};

auto tUndefined = test("Link/undefinedSymbolIsNamed") = []
{
    auto workspace = Workspace {};
    workspace.write("main.cpp", undefinedSource);

    auto result = workspace.run({"c++", "main.cpp", "-o", "program"});

    check(failed(result));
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
    check(!contains(result.errorOutput, "ld.lld"));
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
