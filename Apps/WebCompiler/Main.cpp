#include <EmbeddedCompiler/CommandLine/CommandLine.h>
#include <EmbeddedCompiler/Toolchain/Toolchain.h>

#include <iostream>

namespace
{
namespace Toolchain = EmbeddedCompiler::Toolchain;

EmbeddedCompiler::Subcommand makeClangCommand(Toolchain::Language language,
                                              const std::string& description)
{
    return {.name = Toolchain::getClangCommandName(language),
            .description = description,
            .run = [language](const auto& arguments, auto&)
            { return Toolchain::runClang(language, arguments); }};
}

EmbeddedCompiler::Subcommand makeLinkerCommand()
{
    return {.name = Toolchain::getLinkerCommandName(),
            .description = "Link object files; takes "
                           + Toolchain::getLldCommandName() + "'s arguments",
            .run = [](const auto& arguments, auto&)
            { return Toolchain::runLinker(arguments); }};
}
} // namespace

// The page calls this through callMain(), once per instance of the module.
int main(int argc, char** argv)
{
    auto commandLine = EmbeddedCompiler::CommandLine {};
    commandLine.add(
        makeClangCommand(Toolchain::Language::cxx,
                         "Compile and link C++; takes clang++'s arguments"));
    commandLine.add(makeClangCommand(Toolchain::Language::c,
                                     "Compile and link C; takes clang's arguments"));
    commandLine.add(makeLinkerCommand());
    commandLine.addVersionLine(Toolchain::getClangVersion);
    commandLine.addVersionLine(Toolchain::getLldVersion);

    return commandLine.run({argv + 1, argv + argc},
                           {.out = std::cout, .error = std::cerr});
}
