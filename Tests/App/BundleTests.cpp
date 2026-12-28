#include "Workspace.h"

#include <NanoTest/NanoTest.h>

using namespace nano;
using namespace eacp;

namespace
{
namespace fs = std::filesystem;

const auto bundle = getDataFolder().parent_path().parent_path();

bool isSealed(const Workspace& workspace, const fs::path& app)
{
    return succeeded(workspace.runProgram("/usr/bin/codesign",
                                          {"--verify", "--strict", app.string()}));
}
} // namespace

auto tSignature = test("Bundle/signatureSealsTheWholeBundle") = []
{
    auto workspace = Workspace {};

    check(isSealed(workspace, bundle));
    check(fs::is_regular_file(bundle / "Contents/_CodeSignature/CodeResources"));
};

auto tOnlyCode = test("Bundle/onlyTheExecutableIsBesideIt") = []
{
    for (const auto& entry: fs::directory_iterator {bundle / "Contents/MacOS"})
        check(entry.path() == fs::path {EMBEDDED_COMPILER_APP});
};

auto tNoLibcxx = test("Bundle/hasNoHeadersThatHideTheSdksLibcxx") = []
{ check(!fs::exists(getDataFolder() / "include")); };

auto tCopy = test("Bundle/worksWhenCopiedToAPathWithASpace") = []
{
    auto workspace = Workspace {};
    auto folder = fs::canonical(workspace.folder.path().str()) / "other folder";
    auto copy = folder / bundle.filename();
    auto compiler = (copy / "Contents/MacOS/EmbeddedCompiler").string();

    fs::create_directories(folder);
    fs::copy(bundle, copy, fs::copy_options::recursive);
    check(isSealed(workspace, copy));

    // Needs the shipped headers, the SDK's libc++ and the shipped runtime library.
    workspace.write("main.cpp",
                    "#include <stddef.h>\n"
                    "#include <iostream>\n"
                    "int main()\n"
                    "{\n"
                    "    if (__builtin_available(macOS 11.1, *))\n"
                    "        std::cout << \"copied\";\n"
                    "}\n");

    auto printed = workspace.runProgram(compiler, {"c++", "-print-resource-dir"});
    check(printed.output.starts_with((copy / "Contents/Resources").string() + "/"));

    auto built = workspace.runProgram(
        compiler, {"c++", "-mmacosx-version-min=11.0", "main.cpp", "-o", "program"});

    check(succeeded(built));
    check(built.errorOutput.empty());
    check(workspace.runProgram(workspace.path("program").str()).output == "copied");
    check(isSealed(workspace, copy));
};
