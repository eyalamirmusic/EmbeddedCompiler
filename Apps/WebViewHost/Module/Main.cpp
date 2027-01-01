#include <eacp/Core/Plugins/ReloadableEntry.h>
#include <eacp/GPU/GPU.h>
#include <eacp/Graphics/Graphics.h>

#include <dlfcn.h>
#include <emscripten/em_js.h>
#include <emscripten/emscripten.h>

#include <exception>
#include <string>
#include <string_view>

// An empty window, which shows the View of one side module. HostPage.js says when to load
// it, and hears of each step.

using namespace eacp;

// The state is one of HostPage.js's messages.
EM_JS(void, reportState, (const char* state, const char* text), {
    Module["onViewState"](UTF8ToString(state), UTF8ToString(text));
});

namespace
{
using ViewFactory = Graphics::View* (*) ();
using TableFunction = const Plugins::ReloadableTable* (*) ();

void reportError(const std::string& error)
{
    reportState("error", error.c_str());
}

// As in EmbeddedCompiler/HotReload/ReloadableView.cpp.
ViewFactory findFactory(TableFunction getTable)
{
    if (getTable == nullptr)
        return nullptr;

    const auto wanted =
        std::string_view {Plugins::ReloadableEntry::of(ViewFactory {}).signature};
    const auto& table = *getTable();

    for (auto index = 0; index < table.count; ++index)
        if (wanted == table.entries[index].signature)
            return reinterpret_cast<ViewFactory>(table.entries[index].function);

    return nullptr;
}

struct ViewHolder final : Graphics::View
{
    ViewHolder() { addChildren({content}); }

    void resized() override { content.setBounds(getLocalBounds()); }

    void show(ViewFactory factory)
    {
        content.set(OwningPointer<Graphics::View> {factory()});
        resized();
    }

    Graphics::OptionalView<> content;
};

Graphics::WindowOptions getWindowOptions()
{
    auto options = Graphics::WindowOptions {};
    options.title = "View";

    return options;
}

struct HostWindow : Graphics::ViewWindow<ViewHolder>
{
    HostWindow()
        : ViewWindow(getWindowOptions())
    {
        current = this;
        reportState("ready", "");
    }

    ~HostWindow() { current = nullptr; }

    void showViewOf(void* library)
    {
        const auto factory = findFactory(reinterpret_cast<TableFunction>(
            dlsym(library, Plugins::reloadableTableSymbol)));

        if (factory == nullptr)
        {
            reportError("the view has no EACP_RELOADABLE() with a function that takes "
                        "nothing and returns an eacp::Graphics::View*");
            return;
        }

        try
        {
            view.show(factory);
        }
        catch (const std::exception& e)
        {
            reportError(std::string {"the view's factory threw: "} + e.what());
            return;
        }
        catch (...)
        {
            reportError("the view's factory threw");
            return;
        }

        if (view.content.get() == nullptr)
            reportError("the view's factory returned no view");
        else
            reportState("shown", "");
    }

    static inline HostWindow* current = nullptr;
};
} // namespace

// Called by LoadView.js, once, with the side module's path.
extern "C" EMSCRIPTEN_KEEPALIVE void showViewOfModule(const char* path)
{
    emscripten_dlopen(
        path,
        RTLD_NOW | RTLD_LOCAL,
        nullptr,
        [](void*, void* library)
        {
            if (HostWindow::current != nullptr)
                HostWindow::current->showViewOf(library);
        },
        [](void*) { reportError(std::string {"the view did not load: "} + dlerror()); });
}

int main(int argc, char** argv)
{
    Apps::setCommandLineArgs(argc, argv);
    return Apps::run<HostWindow>();
}
