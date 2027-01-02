#include "BrowserStore.h"
#include "EditableProject.h"

// Apps/DirectoryDemo in a browser. The project starts as a copy of that app's Sample, and
// its files are kept by the browser.

using namespace eacp;

namespace
{
struct DemoWindow : Graphics::ViewWindow<WebDirectoryDemo::EditableProject>
{
    explicit DemoWindow(const Graphics::WindowOptions& options)
        : ViewWindow(options)
    {
        view.open(std::make_unique<WebDirectoryDemo::BrowserStore>());
    }
};
} // namespace

int main()
{
    auto options = Graphics::WindowOptions {};
    options.title = "EmbeddedCompiler: live project";

    return Apps::run<DemoWindow>(options);
}
