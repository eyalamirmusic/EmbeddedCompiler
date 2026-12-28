#pragma once

#include <functional>
#include <iosfwd>
#include <string>
#include <string_view>
#include <vector>

namespace EmbeddedCompiler
{
using Arguments = std::vector<std::string>;

namespace ExitCode
{
constexpr auto success = 0;
constexpr auto usageError = 2;
} // namespace ExitCode

struct Output
{
    std::ostream& out;
    std::ostream& error;
};

struct Subcommand
{
    std::string name;
    std::string description;

    // Receives everything after the subcommand's name; returns the exit code.
    std::function<int(const Arguments&, Output&)> run;
};

class CommandLine
{
public:
    void add(Subcommand subcommand);

    // Adds a line to the output of --version. Called only when it is printed.
    void addVersionLine(std::function<std::string()> getLine);

    // Adds whole lines to the end of the output of --help.
    void addHelp(std::string text);

    // The arguments exclude the executable's own name. Returns the exit code.
    int run(const Arguments& arguments, Output output) const;

private:
    const Subcommand* find(std::string_view name) const;
    void printUsage(std::ostream& stream) const;

    void printVersion(std::ostream& stream) const;

    std::vector<Subcommand> subcommands;
    std::vector<std::function<std::string()>> versionLines;
    std::vector<std::string> helpTexts;
};

std::string getVersionString();
} // namespace EmbeddedCompiler
