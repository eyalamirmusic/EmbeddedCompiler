#include <eacp/Core/Process/Process.h>

#include <NanoTest/NanoTest.h>

#include <string>

using namespace nano;
using namespace eacp;

namespace
{
#ifdef __linux__
const auto lldVersion = std::string {"LLD 23.1.8 (compatible with GNU linkers)\n"};
#else
const auto lldVersion = std::string {"LLD 23.1.8\n"};
#endif
} // namespace

auto tVersion = test("App/versionPrintsAndExitsWithoutAWindow") = []
{
    auto result = Processes::run(EMBEDDED_COMPILER_APP, {"--version"});

    // Windows ends lines with "\r\n".
    std::erase(result.output, '\r');

    check(result.launched);
    check(result.exited);
    check(result.exitCode == 0);
    check(result.output
          == "EmbeddedCompiler 0.1.0\n"
             "clang version 23.1.8\n"
                 + lldVersion);
    check(result.errorOutput.empty());
};

auto tUnknown = test("App/unknownSubcommandExitsNonZero") = []
{
    auto result = Processes::run(EMBEDDED_COMPILER_APP, {"nonsense"});

    check(result.exited);
    check(result.exitCode != 0);
    check(result.output.empty());
    check(!result.errorOutput.empty());
};
