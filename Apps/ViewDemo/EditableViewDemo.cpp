#include "EditableViewDemo.h"

namespace ViewDemo
{
using namespace eacp;

namespace
{
constexpr auto errorShareBelowView = 0.45f;
} // namespace

LiveViewPane::LiveViewPane(const EmbeddedCompiler::PluginSettings& settings)
    : panel(UI::HostOptions {}, settings)
    , live(settings)
{
    // The live view is in front.
    addChildren({panel, live});

    live.onStateChanged = [this] { update(); };
    update();
}

void LiveViewPane::update()
{
    using State = EmbeddedCompiler::ReloadablePlugin::State;

    const auto& plugin = live.getPlugin();
    const auto hasView = live.getContent() != nullptr;
    auto& root = panel.root;

    root.showBuildState(plugin);

    if (plugin.getState() == State::Loaded && !hasView)
        root.status.setText("The plugin made no view");

    if (plugin.getState() != State::Building)
    {
        root.errorShare = hasView ? errorShareBelowView : 1.f;
        root.showError(live.getError());
    }

    resized();
}

void LiveViewPane::resized()
{
    panel.setBounds(getLocalBounds());
    live.setBounds(panel.root.getContentArea(getLocalBounds()));
}

EditableViewDemo::EditableViewDemo(const EmbeddedCompiler::PluginSettings& settings)
    : EditableSource(settings)
    , demo(settings)
{
    setDemo(demo, demo.panel.root);
}
} // namespace ViewDemo
