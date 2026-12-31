#include <EmbeddedCompiler/Window/MainWindow.h>

using namespace eacp;

int main()
{
    auto options = Graphics::WindowOptions {};
    options.title = "EmbeddedCompiler";

    auto settings = EmbeddedCompiler::BuildSettings {};
    settings.compiler = "WebCompiler.wasm";
    settings.output = EmbeddedCompiler::BuildOutput::executable;

    // Without the libraries' debug information the program is a tenth of the size.
    settings.arguments = {"-s"};

    return Apps::run<EmbeddedCompiler::MainWindow>(options, settings);
}
