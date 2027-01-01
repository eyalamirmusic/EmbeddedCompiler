#include "DemoContent.h"

namespace PluginDemo
{
using namespace eacp;

namespace
{
constexpr auto messageFontSize = 44.f;
} // namespace

DemoContent::DemoContent(const EmbeddedCompiler::PluginSettings& settings)
    : ReloadPanel(settings)
    , plugin(settings)
{
    message.setFontSize(messageFontSize);
    message.setJustification(UI::Justification::Centred);

    addChildren({message});

    plugin.onStateChanged = [this] { update(); };
    update();
}

void DemoContent::update()
{
    using State = EmbeddedCompiler::ReloadablePlugin::State;

    showBuildState(plugin);

    if (plugin.getState() == State::Loaded)
        showMessage();
    else if (plugin.getState() != State::Building)
        showError(plugin.getError());
}

void DemoContent::showMessage()
{
    const auto result = plugin.callText("getMessage");

    if (result.succeeded)
    {
        message.setText(result.text);
        showError({});
    }
    else
    {
        showError("getMessage: " + result.text);
    }
}

void DemoContent::resized()
{
    ReloadPanel::resized();
    message.setBounds(getContentArea(getLocalBounds()));
}
} // namespace PluginDemo
