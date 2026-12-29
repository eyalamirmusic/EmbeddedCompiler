#include "MainWindow.h"

#include "EditorMenuBar.h"

namespace EmbeddedCompiler
{
using namespace eacp;

MainWindow::MainWindow(const Graphics::WindowOptions& options,
                       const BuildSettings& settings)
    : ViewWindow(options, settings)
{
    setEditorMenuBar(options.title, window);
}
} // namespace EmbeddedCompiler
