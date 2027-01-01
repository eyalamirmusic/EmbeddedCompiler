#pragma once

#include "ReloadablePlugin.h"

#include <eacp/Graphics/Graphics.h>

#include <functional>
#include <string>

namespace EmbeddedCompiler
{
// Is filled by the view that a plugin makes, and by a new one each time the plugin is
// loaded again. The plugin has to share this process's eacp (HOST_EACP in
// CMake/HotReload.cmake), and to list its factory for eacp:
//
//   #include <eacp/Core/Plugins/ReloadableEntry.h>
//
//   namespace
//   {
//   eacp::Graphics::View* makeView() { return new MyView; }
//   }
//
//   EACP_RELOADABLE(makeView)
//
// Everything else in its sources belongs in an unnamed namespace too, so that two
// generations never share a symbol. See "The module rules" in eacp's Docs/HotReload.md.
class ReloadableView : public eacp::Graphics::View
{
public:
    explicit ReloadableView(const PluginSettings& settings);

    // The plugin's, or null when it has made none. The next generation destroys it.
    [[nodiscard]] eacp::Graphics::View* getContent();

    [[nodiscard]] const ReloadablePlugin& getPlugin() const;

    // The plugin's, or why its factory made no view.
    [[nodiscard]] const std::string& getError() const;

    // Called from the event loop, and must not destroy this.
    std::function<void()> onStateChanged = [] {};

    void resized() override;

private:
    void pluginChanged();
    void replaceContent();

    // Before the content, whose code is the plugin's.
    ReloadablePlugin plugin;
    eacp::Graphics::OptionalView<> content;
    std::string factoryError;
    int contentGeneration = 0;
};
} // namespace EmbeddedCompiler
