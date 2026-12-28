#include "MainWindow.h"

namespace EmbeddedCompiler
{
using namespace eacp;

namespace
{
#if defined(__APPLE__)
// There is no Edit menu: it would take the shortcuts that CodePane handles.
Graphics::MenuBar getMenuBar(const std::string& appName)
{
    auto file = Graphics::Menu {"File"};
    file.add(Graphics::MenuItem::withResponderSelector(
        "Close Window", "performClose:", Graphics::commandKey("w")));

    auto bar = Graphics::MenuBar {};
    bar.add(Graphics::standardApplicationMenu(appName));
    bar.add(std::move(file));

    return bar;
}
#endif
} // namespace

MainWindow::MainWindow(const Graphics::WindowOptions& options,
                       const BuildSettings& settings)
    : ViewWindow(options, settings)
{
#if defined(__APPLE__)
    Graphics::setApplicationMenuBar(getMenuBar(options.title), window);
#endif
}
} // namespace EmbeddedCompiler
