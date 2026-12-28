#include <EmbeddedCompiler/CommandLine/CommandLine.h>

#include <NanoTest/NanoTest.h>

#include <sstream>

using namespace nano;
using namespace EmbeddedCompiler;

namespace
{
struct Result
{
    int exitCode = 0;
    std::string out;
    std::string error;
};

Result runWith(const CommandLine& commandLine, const Arguments& arguments)
{
    auto out = std::ostringstream {};
    auto error = std::ostringstream {};
    auto exitCode = commandLine.run(arguments, {.out = out, .error = error});

    return {exitCode, out.str(), error.str()};
}

Result runWith(const Arguments& arguments)
{
    return runWith(CommandLine {}, arguments);
}

bool contains(const std::string& text, const std::string& part)
{
    return text.find(part) != std::string::npos;
}
} // namespace

auto tVersion = test("CommandLine/versionPrintsNameAndVersion") = []
{
    auto result = runWith({"--version"});

    check(result.exitCode == 0);
    check(result.out == "EmbeddedCompiler 0.1.0\n");
    check(result.error.empty());
};

auto tVersionLines = test("CommandLine/versionPrintsAddedLinesInOrder") = []
{
    auto commandLine = CommandLine {};
    commandLine.addVersionLine([] { return "first 1.0"; });
    commandLine.addVersionLine([] { return "second 2.0"; });

    auto result = runWith(commandLine, {"--version"});

    check(result.exitCode == 0);
    check(result.out == "EmbeddedCompiler 0.1.0\nfirst 1.0\nsecond 2.0\n");
    check(result.error.empty());
};

auto tHelp = test("CommandLine/helpPrintsUsage") = []
{
    auto result = runWith({"--help"});

    check(result.exitCode == 0);
    check(contains(result.out, "Usage:"));
    check(result.error.empty());
};

auto tHelpListsSubcommands = test("CommandLine/helpListsAddedSubcommands") = []
{
    auto commandLine = CommandLine {};
    commandLine.add({"greet", "Say hello", [](const auto&, auto&) { return 0; }});
    commandLine.addHelp("Options of greet:\n  --loud\n");

    auto result = runWith(commandLine, {"--help"});

    check(contains(result.out, "greet"));
    check(contains(result.out, "Say hello"));
    check(contains(result.out, "\n\nOptions of greet:\n  --loud\n"));
};

auto tUnknown = test("CommandLine/unknownSubcommandFailsOnErrorStream") = []
{
    auto result = runWith({"nonsense", "--version"});

    check(result.exitCode != 0);
    check(result.out.empty());
    check(contains(result.error, "'nonsense'"));
};

auto tNoArguments = test("CommandLine/noArgumentsFailsWithUsage") = []
{
    auto result = runWith(Arguments {});

    check(result.exitCode != 0);
    check(result.out.empty());
    check(contains(result.error, "Usage:"));
};

auto tUntouched = test("CommandLine/subcommandReceivesArgumentsUntouched") = []
{
    auto received = Arguments {};
    auto commandLine = CommandLine {};

    commandLine.add({"record",
                     "Record the arguments",
                     [&](const Arguments& arguments, Output&)
                     {
                         received = arguments;
                         return 0;
                     }});

    auto expected = Arguments {"--help", "", "a b", "--version", "-o", "\"x\""};
    auto arguments = expected;
    arguments.insert(arguments.begin(), "record");

    runWith(commandLine, arguments);

    check(received == expected);
};

auto tSubcommandResult = test("CommandLine/subcommandSetsExitCodeAndOutput") = []
{
    auto commandLine = CommandLine {};

    commandLine.add({"fail",
                     "Fail",
                     [](const Arguments&, Output& output)
                     {
                         output.out << "to out";
                         output.error << "to error";
                         return 42;
                     }});

    auto result = runWith(commandLine, {"fail"});

    check(result.exitCode == 42);
    check(result.out == "to out");
    check(result.error == "to error");
};
