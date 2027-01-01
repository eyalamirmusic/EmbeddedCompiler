#include "ViewPane.h"

#include <Miro/Reflect.h>

#include <emscripten/em_js.h>
#include <emscripten/emscripten.h>

EM_JS_DEPS(view_pane, "$UTF8ToString,$callUserCallback,$stringToNewUTF8,free");

EM_JS(void, openViewPane, (), {
    viewPane.open({
        onState: state => callUserCallback(() => {
            const type = stringToNewUTF8(state.type);
            const text = stringToNewUTF8(state.text);
            _receiveViewState(type, text, state.loaded ?? 0, state.total ?? 0);
            _free(text);
            _free(type);
        }),
        onSave: () => callUserCallback(() => _receiveViewSave()),
    });
});

EM_JS(void, showInViewPane, (const char* files), {
    viewPane.show(JSON.parse(UTF8ToString(files)));
});

EM_JS(void, cancelInViewPane, (), { viewPane.cancel(); });

EM_JS(void, placeViewPane, (float x, float y, float width, float height), {
    viewPane.setBounds(x, y, width, height);
});

namespace WebViewDemo
{
using namespace eacp;

namespace
{
ViewPane* current = nullptr;
} // namespace

ViewPane::ViewPane()
{
    current = this;
    openViewPane();
}

ViewPane::~ViewPane()
{
    current = nullptr;
}

void ViewPane::show(const SourceFiles& files)
{
    showInViewPane(Miro::toJSONString(files).c_str());
}

void ViewPane::cancel()
{
    cancelInViewPane();
}

void ViewPane::setBounds(const Graphics::Rect& bounds)
{
    placeViewPane(bounds.x, bounds.y, bounds.w, bounds.h);
}
} // namespace WebViewDemo

extern "C" EMSCRIPTEN_KEEPALIVE void
    receiveViewState(const char* type, const char* text, double loaded, double total)
{
    if (WebViewDemo::current != nullptr)
        WebViewDemo::current->onState({type, text, loaded, total});
}

extern "C" EMSCRIPTEN_KEEPALIVE void receiveViewSave()
{
    if (WebViewDemo::current != nullptr)
        WebViewDemo::current->onSave();
}
