#include "Workspace.h"

#include <NanoTest/NanoTest.h>

using namespace nano;
using namespace eacp;

namespace
{
const auto usesVector = std::string {"#include <vector>\n"
                                     "int sum(const std::vector<int>& values)\n"
                                     "{\n"
                                     "    auto copy = values;\n"
                                     "    copy.push_back(1);\n"
                                     "    auto total = 0;\n"
                                     "    for (auto value: copy)\n"
                                     "        total += value;\n"
                                     "    return total;\n"
                                     "}\n"};
} // namespace

auto tVector = test("Compile/standardLibraryHeaderCompilesToAnObject") = []
{
    auto workspace = Workspace {};
    workspace.write("sum.cpp", usesVector);

    auto result = workspace.run({"c++", "-c", "sum.cpp", "-o", "sum.o"});

    check(succeeded(result));
    check(result.errorOutput.empty());
    check(workspace.hasObject("sum.o"));
};

auto tBroken = test("Compile/errorNamesTheFileAndLine") = []
{
    auto workspace = Workspace {};
    workspace.write("broken.cpp", "int fine;\nint broken = missing;\n");

    auto result = workspace.run({"c++", "-c", "broken.cpp", "-o", "broken.o"});

    check(failed(result));
    check(contains(result.errorOutput, "broken.cpp:2:"));
    check(contains(result.errorOutput, "error:"));
    check(!Files::exists(workspace.path("broken.o")));
};

auto tTwoSources = test("Compile/twoSourcesGiveTwoObjects") = []
{
    auto workspace = Workspace {};
    workspace.write("first.cpp", usesVector);
    workspace.write("second.cpp", usesVector);

    auto result = workspace.run({"c++", "-O2", "-c", "first.cpp", "second.cpp"});

    check(succeeded(result));
    check(workspace.hasObject("first.o"));
    check(workspace.hasObject("second.o"));
};

auto tBrokenOfTwo = test("Compile/oneBrokenSourceStillCompilesTheOther") = []
{
    auto workspace = Workspace {};
    workspace.write("broken.cpp", "int broken = missing;\n");
    workspace.write("fine.cpp", usesVector);

    auto result = workspace.run({"c++", "-c", "broken.cpp", "fine.cpp"});

    check(failed(result));
    check(!Files::exists(workspace.path("broken.o")));
    check(workspace.hasObject("fine.o"));
};

auto tC = test("Compile/ccCompilesC") = []
{
    auto workspace = Workspace {};
    workspace.write("main.c",
                    "#include <stddef.h>\n"
                    "#include <stdio.h>\n"
                    "int show(size_t new) { return printf(\"%zu\", new); }\n");

    auto result = workspace.run({"cc", "-c", "main.c", "-o", "main.o"});

    check(succeeded(result));
    check(workspace.hasObject("main.o"));
};

auto tAssembly = test("Compile/assemblyInputGivesAnObject") = []
{
    auto workspace = Workspace {};
    workspace.write("plain.s", ".globl value\n.data\nvalue: .byte 1\n");
    workspace.write("macro.S", "#define VALUE 1\n.data\n.byte VALUE\n");

    auto result = workspace.run({"cc", "-c", "plain.s", "macro.S"});

    check(succeeded(result));
    check(workspace.hasObject("plain.o"));
    check(workspace.hasObject("macro.o"));
};

auto tResponseFile = test("Compile/argumentsCanComeFromAResponseFile") = []
{
    auto workspace = Workspace {};
    workspace.write("sum.cpp", usesVector);
    workspace.write("arguments.txt", "-c sum.cpp\n-o sum.o\n");

    auto result = workspace.run({"c++", "@arguments.txt"});

    check(succeeded(result));
    check(workspace.hasObject("sum.o"));
};

auto tUnicodePath = test("Compile/pathsCanHaveAnyLetters") = []
{
    // Hebrew and French letters, which no single Windows code page has.
    const auto name = std::string {"\xD7\x90\xC3\xA9"};

    auto workspace = Workspace {};
    workspace.write(name + ".cpp", usesVector);

    auto result = workspace.run({"c++", "-c", name + ".cpp", "-o", name + ".o"});

    check(succeeded(result));
    check(result.errorOutput.empty());
    check(workspace.hasObject(name + ".o"));
};

#ifndef _WIN32
auto tOtherDirectory = test("Compile/worksThroughASymlinkFromAnotherDirectory") = []
{
    auto workspace = Workspace {};
    workspace.write("sum.cpp", usesVector);
    workspace.write("run.sh",
                    "ln -s \"$1\" linked && PATH=\"$PWD:$PATH\" && cd / && "
                    "exec linked c++ -c \"$2/sum.cpp\" -o \"$2/sum.o\"\n");

    auto result = workspace.runProgram(
        "/bin/sh", {"run.sh", EMBEDDED_COMPILER_APP, workspace.folder.path().str()});

    check(succeeded(result));
    check(workspace.hasObject("sum.o"));
};
#endif
