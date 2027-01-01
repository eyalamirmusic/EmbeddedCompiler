#include "LiveViewDemo.h"

// The source of Apps/ViewDemo and the View that it makes, in a browser. Each save compiles
// the text of the editor there. It is not stored anywhere.

using namespace eacp;

int main()
{
    auto options = Graphics::WindowOptions {};
    options.title = "EmbeddedCompiler: live view";

    return Apps::run<Graphics::ViewWindow<WebViewDemo::LiveViewDemo>>(options);
}
