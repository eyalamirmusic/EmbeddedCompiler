#pragma once

#include <EmbeddedCompiler/HotReload/ReloadablePlugin.h>

#include <eacp/UI/UI.h>

#include <string>

namespace PluginDemo
{
// Shows the text that the plugin's getMessage() returns. While there is a newer
// plugin that does not compile or gives no text, the last text stays.
struct DemoContent final : eacp::UI::Component
{
    explicit DemoContent(const EmbeddedCompiler::PluginSettings& settings);

    void showEditorState(const std::string& text, bool needsAttention);

    void resized() override;

    eacp::UI::Label message;
    eacp::UI::Label editorState;
    eacp::UI::Label source;
    eacp::UI::Label status;
    eacp::UI::TextEditor error;

private:
    void update();
    void showMessage();
    void showError(const std::string& text);

    EmbeddedCompiler::ReloadablePlugin plugin;
};

using DemoView = eacp::UI::HostFor<DemoContent>;
} // namespace PluginDemo
