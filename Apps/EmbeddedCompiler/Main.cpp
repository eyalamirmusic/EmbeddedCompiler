#include <EmbeddedCompiler/CommandLine/CommandLine.h>
#include <EmbeddedCompiler/Toolchain/Toolchain.h>
#include <EmbeddedCompiler/Window/MainWindow.h>

#include <iostream>

using namespace eacp;

namespace
{
EmbeddedCompiler::Subcommand
    makeClangCommand(EmbeddedCompiler::Toolchain::Language language,
                     const std::string& description)
{
    return {.name = EmbeddedCompiler::Toolchain::getClangCommandName(language),
            .description = description,
            .run = [language](const auto& arguments, auto&)
            { return EmbeddedCompiler::Toolchain::runClang(language, arguments); }};
}

int runCommandLine(const EmbeddedCompiler::Arguments& arguments)
{
    using EmbeddedCompiler::Toolchain::Language;

    auto commandLine = EmbeddedCompiler::CommandLine {};
    commandLine.add(makeClangCommand(
        Language::cxx, "Compile and link C++; takes clang++'s arguments"));
    commandLine.add(makeClangCommand(Language::c,
                                     "Compile and link C; takes clang's arguments"));
    commandLine.add(
        {.name = EmbeddedCompiler::Toolchain::getLinkerCommandName(),
         .description = "Link object files; takes "
                        + EmbeddedCompiler::Toolchain::getLldCommandName()
                        + "'s arguments",
         .run = [](const auto& linkerArguments, auto&)
         { return EmbeddedCompiler::Toolchain::runLinker(linkerArguments); }});
    commandLine.addHelp(
        "Options of c++ and cc besides clang's:\n"
        "  --system-toolchain  Use the machine's C library headers, C++ library and\n"
        "                      GCC in place of the ones beside EmbeddedCompiler\n"
        "                      (no effect on macOS)\n");
    commandLine.addVersionLine(EmbeddedCompiler::Toolchain::getClangVersion);
    commandLine.addVersionLine(EmbeddedCompiler::Toolchain::getLldVersion);

    return commandLine.run(arguments, {.out = std::cout, .error = std::cerr});
}

int runWindow(int argc, char** argv)
{
    auto options = Graphics::WindowOptions {};
    options.title = "EmbeddedCompiler";
    options.width = 960;
    options.height = 680;
    options.minWidth = 480;
    options.minHeight = 320;

    Apps::setCommandLineArgs(argc, argv);
    return Apps::run<EmbeddedCompiler::MainWindow>(options);
}
} // namespace

int main(int argc, char** argv)
{
    if (argc > 1)
        return runCommandLine({argv + 1, argv + argc});

    return runWindow(argc, argv);
}
