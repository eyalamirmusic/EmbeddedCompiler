#include "Toolchain.h"

#include "Cc1.h"
#include "Lld.h"

#include <clang/Basic/Diagnostic.h>
#include <clang/Basic/DiagnosticIDs.h>
#include <clang/Basic/DiagnosticOptions.h>
#include <clang/Driver/Compilation.h>
#include <clang/Driver/Driver.h>
#include <llvm/Support/VirtualFileSystem.h>
#include <llvm/Support/raw_ostream.h>
#include <llvm/TargetParser/Host.h>

#include <memory>

namespace EmbeddedCompiler::Toolchain
{
namespace
{
std::string firstLine(const std::string& text)
{
    return text.substr(0, text.find('\n'));
}
} // namespace

std::string getClangVersion()
{
    auto options = clang::DiagnosticOptions {};
    auto ignored = clang::IgnoringDiagConsumer {};
    auto diagnostics = clang::DiagnosticsEngine {
        clang::DiagnosticIDs::create(), options, &ignored, false};

    auto driver = clang::driver::Driver {
        "clang", llvm::sys::getDefaultTargetTriple(), diagnostics};
    driver.CC1Main = runCc1;

    auto compilation = std::unique_ptr<clang::driver::Compilation> {
        driver.BuildCompilation({"clang", "--no-default-config"})};

    if (compilation == nullptr)
        return {};

    auto text = std::string {};
    auto stream = llvm::raw_string_ostream {text};
    driver.PrintVersion(*compilation, stream);

    return firstLine(text);
}

std::string getLldVersion()
{
    auto text = std::string {};
    auto stream = llvm::raw_string_ostream {text};

    runLld({"--version"}, stream, llvm::nulls());

    return firstLine(text);
}
} // namespace EmbeddedCompiler::Toolchain
