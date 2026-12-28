#include "Workspace.h"

#include <NanoTest/NanoTest.h>

using namespace nano;
using namespace eacp;

namespace
{
constexpr auto* oldestMacOS = "-mmacosx-version-min=11.0";

// Both versions are newer than the oldest one, so both checks happen at run time.
const auto availabilitySource =
    std::string {"#include <stdio.h>\n"
                 "int main(void)\n"
                 "{\n"
                 "    if (__builtin_available(macOS 11.1, *))\n"
                 "        printf(\"has 11.1;\");\n"
                 "    if (__builtin_available(macOS 99, *))\n"
                 "        printf(\"has 99;\");\n"
                 "    return 0;\n"
                 "}\n"};
} // namespace

auto tAvailability = test("AppleRuntimes/availabilityChecksLinkAndRun") = []
{
    auto workspace = Workspace {};
    workspace.write("main.c", availabilitySource);
    workspace.write("main.cpp", availabilitySource);

    for (const auto& [language, source]:
         {std::pair {"cc", "main.c"}, std::pair {"c++", "main.cpp"}})
    {
        auto built = workspace.run({language, oldestMacOS, source, "-o", "program"});

        check(succeeded(built));
        check(built.errorOutput.empty());

        auto ran = workspace.runProgram(workspace.path("program").str());

        check(succeeded(ran));
        check(ran.output == "has 11.1;");
    }
};

auto tLibraryPlace = test("AppleRuntimes/libraryIsWhereTheDriverLooks") = []
{
    auto workspace = Workspace {};
    workspace.write("main.c", availabilitySource);

    auto printed = workspace.run({"cc", "-print-resource-dir"});
    check(succeeded(printed));

    auto resources = printed.output.substr(0, printed.output.find('\n'));
    auto library = resources + "/lib/darwin/libclang_rt.osx.a";

    check(resources.starts_with(getDataFolder().string() + "/"));
    check(Files::isFile(FilePath {library}));

    auto planned =
        workspace.run({"cc", "-###", oldestMacOS, "main.c", "-o", "program"});

    check(succeeded(planned));
    check(contains(planned.errorOutput, '"' + library + '"'));
};
