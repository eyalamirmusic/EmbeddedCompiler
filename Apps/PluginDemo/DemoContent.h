#pragma once

#include <ReloadDemo/ReloadPanel.h>

namespace PluginDemo
{
// Shows the text that the plugin's getMessage() returns. While there is a newer
// plugin that does not compile or gives no text, the last text stays.
struct DemoContent final : ReloadDemo::ReloadPanel
{
    explicit DemoContent(const EmbeddedCompiler::PluginSettings& settings);

    void resized() override;

    eacp::UI::Label message;

private:
    void update();
    void showMessage();

    EmbeddedCompiler::ReloadablePlugin plugin;
};

using DemoView = eacp::UI::HostFor<DemoContent>;
} // namespace PluginDemo
