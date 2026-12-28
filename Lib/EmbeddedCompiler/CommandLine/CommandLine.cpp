#include "CommandLine.h"

#include <algorithm>
#include <iomanip>
#include <ostream>
#include <utility>

namespace EmbeddedCompiler
{
std::string getVersionString()
{
    return EMBEDDED_COMPILER_VERSION;
}

void CommandLine::add(Subcommand subcommand)
{
    subcommands.push_back(std::move(subcommand));
}

void CommandLine::addVersionLine(std::function<std::string()> getLine)
{
    versionLines.push_back(std::move(getLine));
}

void CommandLine::addHelp(std::string text)
{
    helpTexts.push_back(std::move(text));
}

int CommandLine::run(const Arguments& arguments, Output output) const
{
    if (arguments.empty())
    {
        printUsage(output.error);
        return ExitCode::usageError;
    }

    const auto& name = arguments.front();

    if (name == "--version")
    {
        printVersion(output.out);
        return ExitCode::success;
    }

    if (name == "--help")
    {
        printUsage(output.out);
        return ExitCode::success;
    }

    if (const auto* subcommand = find(name))
        return subcommand->run({arguments.begin() + 1, arguments.end()}, output);

    output.error << "EmbeddedCompiler: error: unknown command '" << name << "'\n"
                 << "Run 'EmbeddedCompiler --help' for usage.\n";

    return ExitCode::usageError;
}

const Subcommand* CommandLine::find(std::string_view name) const
{
    auto found = std::ranges::find(subcommands, name, &Subcommand::name);
    return found == subcommands.end() ? nullptr : &*found;
}

void CommandLine::printVersion(std::ostream& stream) const
{
    stream << "EmbeddedCompiler " << getVersionString() << '\n';

    for (const auto& getLine: versionLines)
        stream << getLine() << '\n';
}

void CommandLine::printUsage(std::ostream& stream) const
{
    stream << "Usage:\n"
              "  EmbeddedCompiler              Open the window\n"
              "  EmbeddedCompiler --version    Print the version\n"
              "  EmbeddedCompiler --help       Print this help\n";

    if (subcommands.empty())
        return;

    stream << "  EmbeddedCompiler <command> [arguments...]\n\nCommands:\n";

    constexpr auto nameWidth = 8;

    for (const auto& subcommand: subcommands)
        stream << "  " << std::left << std::setw(nameWidth) << subcommand.name
               << subcommand.description << '\n';

    for (const auto& text: helpTexts)
        stream << '\n' << text;
}
} // namespace EmbeddedCompiler
