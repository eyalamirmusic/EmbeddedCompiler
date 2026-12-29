#include "Workspace.h"

#include <NanoTest/NanoTest.h>

#include <cstdlib>
#include <list>

using namespace nano;
using namespace eacp;

namespace
{
const auto answerSource =
    std::string {"#include <string>\n"
                 "#include <vector>\n"
                 "extern \"C\" __declspec(dllexport) int answer()\n"
                 "{\n"
                 "    auto words = std::vector<std::string> {\"40\", \"2\"};\n"
                 "    auto sum = 0;\n"
                 "    for (const auto& word: words)\n"
                 "        sum += std::stoi(word);\n"
                 "    return sum;\n"
                 "}\n"};

// Changes a variable for the programs started here, and removes it if value is
// empty.
class EnvironmentChange
{
public:
    EnvironmentChange(const std::string& nameToUse, const std::string& value)
        : name(nameToUse)
    {
        if (const auto* current = std::getenv(name.c_str()))
            previous = current;

        _putenv_s(name.c_str(), value.c_str());
    }

    ~EnvironmentChange() { _putenv_s(name.c_str(), previous.c_str()); }

    EnvironmentChange(const EnvironmentChange&) = delete;
    EnvironmentChange& operator=(const EnvironmentChange&) = delete;

private:
    std::string name;
    std::string previous;
};

// What a Visual Studio command prompt sets, and a plain one does not.
struct PlainPrompt
{
    explicit PlainPrompt(const std::string& path)
    {
        for (const auto* name: {"INCLUDE",
                                "LIB",
                                "LIBPATH",
                                "VCINSTALLDIR",
                                "VCToolsInstallDir",
                                "VSINSTALLDIR",
                                "WindowsSdkDir",
                                "UniversalCRTSdkDir"})
            changes.emplace_back(name, "");

        changes.emplace_back("PATH", path);
    }

    std::list<EnvironmentChange> changes;
};

bool usesRuntimeDll(const Workspace& workspace, const std::string& name)
{
    return contains(Files::readFile(workspace.path(name)), "VCRUNTIME140.dll");
}
} // namespace

auto tSharedLibrary = test("Link/oneCommandBuildsALoadableDll") = []
{
    auto workspace = Workspace {};
    workspace.write("answer.cpp", answerSource);

    auto result =
        workspace.run({"c++", "-shared", "answer.cpp", "-o", "answer.dll"});

    check(succeeded(result));
    check(result.errorOutput.empty());
    check(callAnswer(workspace.path("answer.dll")) == 42);
    check(usesRuntimeDll(workspace, "answer.dll"));
    check(workspace.temporariesAreGone());
};

auto tPlainPrompt = test("Link/needsNoVisualStudioPromptOrLinkerOnThePath") = []
{
    auto workspace = Workspace {};
    workspace.write("answer.cpp", answerSource);

    // Starting one of these fails.
    for (const auto* linker: {"lld-link.exe", "link.exe", "ld.exe"})
        workspace.write(linker, "not a program");

    auto prompt = PlainPrompt {workspace.folder.path().str()};

    auto result =
        workspace.run({"c++", "-shared", "answer.cpp", "-o", "answer.dll"});

    check(succeeded(result));
    check(result.errorOutput.empty());
    check(callAnswer(workspace.path("answer.dll")) == 42);
};

auto tPlannedLinker = test("Link/plansTheAppItselfAsTheLinker") = []
{
    auto workspace = Workspace {};
    workspace.write("answer.cpp", answerSource);

    auto result =
        workspace.run({"c++", "-###", "-shared", "answer.cpp", "-o", "answer.dll"});

    check(succeeded(result));
    check(contains(result.errorOutput, "EmbeddedCompiler.exe\" \"ld\" "));
    check(contains(result.errorOutput, "\"-defaultlib:msvcrt\""));
    check(!contains(result.errorOutput, "lld-link"));
    check(!contains(result.errorOutput, "libcmt"));
};

auto tStaticRuntime = test("Link/staticRuntimeCanBeAskedFor") = []
{
    auto workspace = Workspace {};
    workspace.write("answer.cpp", answerSource);

    auto result = workspace.run({"c++",
                                 "-fms-runtime-lib=static",
                                 "-shared",
                                 "answer.cpp",
                                 "-o",
                                 "answer.dll"});

    check(succeeded(result));
    check(result.errorOutput.empty());
    check(callAnswer(workspace.path("answer.dll")) == 42);
    check(!usesRuntimeDll(workspace, "answer.dll"));
};

auto tExecutable = test("Link/twoSourcesBuildARunnableProgram") = []
{
    auto workspace = Workspace {};
    workspace.write("seven.cpp",
                    "#include <stdexcept>\n"
                    "int seven() { throw std::runtime_error {\"seven\"}; }\n");
    workspace.write("main.cpp",
                    "#include <iostream>\n"
                    "#include <stdexcept>\n"
                    "int seven();\n"
                    "int main()\n"
                    "{\n"
                    "    try { return seven(); }\n"
                    "    catch (const std::runtime_error& error)\n"
                    "    {\n"
                    "        std::cout << error.what();\n"
                    "        return 7;\n"
                    "    }\n"
                    "}\n");

    auto built =
        workspace.run({"c++", "-g", "main.cpp", "seven.cpp", "-o", "program.exe"});

    check(succeeded(built));
    check(built.errorOutput.empty());
    check(workspace.temporariesAreGone());
    check(Files::isFile(workspace.path("program.pdb")));

    auto ran = workspace.runProgram(workspace.path("program.exe").str());

    check(ran.exited);
    check(ran.exitCode == 7);
    check(ran.output == "seven");
};

auto tLd = test("Link/ldLinksAnObjectDirectly") = []
{
    auto workspace = Workspace {};
    workspace.write("answer.c",
                    "__declspec(dllexport) int answer(void) { return 42; }\n");

    check(succeeded(workspace.run({"cc", "-c", "answer.c", "-o", "answer.obj"})));
    check(workspace.hasObject("answer.obj"));

    // Without a C runtime, because ld looks for its libraries only in LIB.
    auto result = workspace.run({"ld",
                                 "/dll",
                                 "/noentry",
                                 "/nodefaultlib",
                                 "/out:answer.dll",
                                 "answer.obj"});

    check(succeeded(result));
    check(callAnswer(workspace.path("answer.dll")) == 42);
};

auto tLdFails = test("Link/ldReportsAMissingInput") = []
{
    auto workspace = Workspace {};

    auto result = workspace.run({"ld", "absent.obj", "/out:program.exe"});

    check(failed(result));
    check(contains(result.errorOutput, "absent.obj"));
};

auto tUndefined = test("Link/undefinedSymbolIsNamed") = []
{
    auto workspace = Workspace {};
    workspace.write("main.cpp",
                    "int missingFunction();\n"
                    "int main() { return missingFunction(); }\n");

    auto result = workspace.run({"c++", "main.cpp", "-o", "program.exe"});

    check(failed(result));
    check(contains(result.errorOutput, "lld-link: error: undefined symbol: "));
    check(contains(result.errorOutput, "missingFunction"));
    check(!Files::exists(workspace.path("program.exe")));
    check(workspace.temporariesAreGone());
};

auto tFatal = test("Link/fatalLinkerErrorCleansUp") = []
{
    auto workspace = Workspace {};
    workspace.write("main.cpp", "int main() {}\n");
    workspace.write("broken.lib", "!<arch>\nnot an archive");

    auto result =
        workspace.run({"c++", "main.cpp", "broken.lib", "-o", "program.exe"});

    check(failed(result));
    check(contains(result.errorOutput, "broken.lib"));
    check(!Files::exists(workspace.path("program.exe")));
    check(workspace.temporariesAreGone());
};

auto tCompileError = test("Link/compileErrorStopsTheLink") = []
{
    auto workspace = Workspace {};
    workspace.write("main.cpp", "int main() {}\n");
    workspace.write("broken.cpp", "int broken = missing;\n");

    auto result =
        workspace.run({"c++", "main.cpp", "broken.cpp", "-o", "program.exe"});

    check(failed(result));
    check(contains(result.errorOutput, "broken.cpp:1:"));
    check(!contains(result.errorOutput, "lld-link"));
    check(!Files::exists(workspace.path("program.exe")));
    check(workspace.temporariesAreGone());
};

auto tOtherLinker = test("Link/askingForAnotherLinkerFails") = []
{
    auto workspace = Workspace {};
    workspace.write("main.cpp", "int main() {}\n");

    for (const auto* option: {"-fuse-ld=link", "--ld-path=C:/absent/link.exe"})
    {
        auto result =
            workspace.run({"c++", option, "main.cpp", "-o", "program.exe"});

        check(failed(result));
        check(contains(result.errorOutput,
                       "'" + std::string {option} + "' is not supported"));
        check(!Files::exists(workspace.path("program.exe")));
    }
};

auto tOtherSystem = test("Link/linkingForAnotherSystemIsRejected") = []
{
    auto workspace = Workspace {};
    workspace.write("main.c", "int main(void) { return 0; }\n");

    for (const auto* target:
         {"--target=x86_64-linux-gnu", "--target=x86_64-w64-mingw32"})
    {
        auto result = workspace.run({"cc", target, "main.c", "-o", "program"});

        check(failed(result));
        check(contains(result.errorOutput, "linking for '"));
        check(contains(result.errorOutput, "' is not supported"));
        check(!Files::exists(workspace.path("program")));
    }
};

auto tMissingTools = test("Link/missingToolsOrSdkAreReported") = []
{
    auto workspace = Workspace {};
    workspace.write("answer.cpp", answerSource);

    struct Case
    {
        const char* option;
        const char* message;
    };

    for (const auto& [option, message]:
         {Case {"-Xmicrosoft-visualc-tools-root", "no Visual Studio C++ tools"},
          Case {"-Xmicrosoft-windows-sdk-root", "no Windows SDK found"}})
    {
        auto result = workspace.run({"c++",
                                     option,
                                     "C:/absent",
                                     "-shared",
                                     "answer.cpp",
                                     "-o",
                                     "answer.dll"});

        check(failed(result));
        check(contains(result.errorOutput, message));
        check(contains(result.errorOutput, "install Visual Studio Build Tools"));
        check(!Files::exists(workspace.path("answer.dll")));
    }
};
