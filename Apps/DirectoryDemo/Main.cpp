#include "EditableFolder.h"

#include <EmbeddedCompiler/HotReload/PluginTarget.h>
#include <EmbeddedCompiler/Window/EditorMenuBar.h>

// The C++ files of a folder, and the view that they make together. EmbeddedCompiler
// compiles all of them when the folder is opened, and again each time one is saved.
//
//   DirectoryDemo [folder]
//
// Without a folder it opens one of its own, which starts as a copy of Sample.

using namespace eacp;

namespace
{
Graphics::WindowOptions getWindowOptions()
{
    auto options = Graphics::WindowOptions {};
    options.title = "Directory Demo";
    options.width = 1400;
    options.height = 700;
    options.minWidth = 900;
    options.minHeight = 320;

    return options;
}

struct DemoWindow : Graphics::ViewWindow<DirectoryDemo::EditableFolder>
{
    explicit DemoWindow(const Graphics::WindowOptions& options)
        : ViewWindow(options,
                     EmbeddedCompiler::getPluginSettings(),
                     DirectoryDemo::getFirstFolder(
                         Apps::commandLineArgs(), DirectoryDemo::getStarterFolder()))
    {
        const auto create = Graphics::MenuItem::withAction(
            "New Folder...",
            [this] { view.createFolder(); },
            Graphics::commandKey("n"));

        const auto open = Graphics::MenuItem::withAction(
            "Open Folder...",
            [this] { view.chooseFolder(); },
            Graphics::commandKey("o"));

        EmbeddedCompiler::setEditorMenuBar(options.title, window, {create, open});
    }
};
} // namespace

int main(int argc, char** argv)
{
    Apps::setCommandLineArgs(argc, argv);
    return Apps::run<DemoWindow>(getWindowOptions());
}
