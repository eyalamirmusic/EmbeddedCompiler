#pragma once

#include <EmbeddedCompiler/HotReload/ReloadableView.h>
#include <ReloadDemo/EditableSource.h>

namespace ViewDemo
{
// The view that the plugin makes, in the middle of the panel. While there is a newer
// plugin that does not compile or load, the last view stays above the error. Without a
// view the error has all of the room.
class LiveViewPane final : public eacp::Graphics::View
{
public:
    explicit LiveViewPane(const EmbeddedCompiler::PluginSettings& settings);

    void resized() override;

    eacp::UI::HostFor<ReloadDemo::ReloadPanel> panel;
    EmbeddedCompiler::ReloadableView live;

private:
    void update();
};

// The content of the window: the source of the view, and beside it the view.
class EditableViewDemo final : public ReloadDemo::EditableSource
{
public:
    explicit EditableViewDemo(const EmbeddedCompiler::PluginSettings& settings);

    LiveViewPane demo;
};
} // namespace ViewDemo
