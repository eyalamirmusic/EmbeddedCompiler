#include "EditorMenuBar.h"

namespace EmbeddedCompiler
{
using namespace eacp;

#if defined(__APPLE__)
void setEditorMenuBar(const std::string& appName, Graphics::Window& window)
{
    auto file = Graphics::Menu {"File"};
    file.add(Graphics::MenuItem::withResponderSelector(
        "Close Window", "performClose:", Graphics::commandKey("w")));

    auto bar = Graphics::MenuBar {};
    bar.add(Graphics::standardApplicationMenu(appName));
    bar.add(std::move(file));

    Graphics::setApplicationMenuBar(bar, window);
}
#else
void setEditorMenuBar(const std::string&, Graphics::Window&) {}
#endif
} // namespace EmbeddedCompiler
