#include "EditableViewDemo.h"

#include <EmbeddedCompiler/HotReload/PluginTarget.h>
#include <EmbeddedCompiler/Window/EditorMenuBar.h>

// Views.cpp beside this file, and the view that it makes. EmbeddedCompiler compiles that
// file when the app starts, and again each time it is saved.

using namespace eacp;

namespace
{
Graphics::WindowOptions getWindowOptions()
{
    auto options = Graphics::WindowOptions {};
    options.title = "View Demo";
    options.width = 1200;
    options.height = 600;
    options.minWidth = 720;
    options.minHeight = 320;

    return options;
}

struct DemoWindow : Graphics::ViewWindow<ViewDemo::EditableViewDemo>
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
