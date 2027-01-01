#include "EditorMenuBar.h"

namespace EmbeddedCompiler
{
using namespace eacp;

#if defined(__APPLE__)
void setEditorMenuBar(const std::string& appName,
                      Graphics::Window& window,
                      const Vector<Graphics::MenuItem>& fileItems)
{
    auto file = Graphics::Menu {"File"};

    for (const auto& item: fileItems)
        file.add(item);

    file.add(Graphics::MenuItem::withResponderSelector(
        "Close Window", "performClose:", Graphics::commandKey("w")));

    auto bar = Graphics::MenuBar {};
    bar.add(Graphics::standardApplicationMenu(appName));
    bar.add(std::move(file));

    Graphics::setApplicationMenuBar(bar, window);
}
#else
void setEditorMenuBar(const std::string&,
                      Graphics::Window&,
                      const Vector<Graphics::MenuItem>&)
{
}
#endif
} // namespace EmbeddedCompiler
