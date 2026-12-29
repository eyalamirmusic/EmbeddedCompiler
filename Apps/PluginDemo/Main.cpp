#include "EditableDemo.h"

#include <EmbeddedCompiler/HotReload/PluginTarget.h>
#include <EmbeddedCompiler/Window/EditorMenuBar.h>

using namespace eacp;

namespace
{
Graphics::WindowOptions getWindowOptions()
{
    auto options = Graphics::WindowOptions {};
    options.title = "Plugin Demo";
    options.width = 1200;
    options.height = 560;
    options.minWidth = 720;
    options.minHeight = 320;

    return options;
}

struct DemoWindow : Graphics::ViewWindow<PluginDemo::EditableDemo>
{
    explicit DemoWindow(const Graphics::WindowOptions& options)
        : ViewWindow(options, EmbeddedCompiler::getPluginSettings())
    {
        EmbeddedCompiler::setEditorMenuBar(options.title, window);
    }
};
} // namespace

int main(int argc, char** argv)
{
    Apps::setCommandLineArgs(argc, argv);
    return Apps::run<DemoWindow>(getWindowOptions());
}
