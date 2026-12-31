#include "Toolbar.h"

namespace EmbeddedCompiler
{
using namespace eacp;

namespace
{
constexpr auto margin = 8.f;
constexpr auto gap = 8.f;
constexpr auto buttonWidth = 84.f;
constexpr auto executableWidth = 104.f;

void showTone(UI::Label& label, StatusTone tone)
{
    if (tone == StatusTone::good)
        label.setColour({0.47f, 0.80f, 0.53f});
    else if (tone == StatusTone::bad)
        label.setColour({0.95f, 0.48f, 0.46f});
    else
        label.setThemeColour(UI::ThemeKeys::dimText);
}
} // namespace

ToolbarButton::ToolbarButton(const std::string& text)
    : button(text)
{
    addAndMakeVisible(button);
}

void ToolbarButton::setEnabled(bool shouldBeEnabled)
{
    if (enabled == shouldBeEnabled)
        return;

    enabled = shouldBeEnabled;
    button.setInterceptsMouseClicks(enabled);
    repaint();
}

bool ToolbarButton::isEnabled() const
{
    return enabled;
}

void ToolbarButton::resized()
{
    button.setBounds(getLocalBounds());
}

void ToolbarButton::paintOverChildren(UI::Graphics& g)
{
    if (enabled)
        return;

    constexpr auto fade = 0.65f;

    auto colour = getHostTheme().get(UI::ThemeKeys::background);
    colour.a = fade;

    g.setColour(colour);
    g.fillRect(getLocalBounds());
}

ToolbarContent::ToolbarContent()
{
    executable.setWantsKeyboardFocus(false);
    addChildren({build, cancel, executable, status});
    show(getReadyState());
}

void ToolbarContent::show(const BuildState& state)
{
    build.setEnabled(state.canBuild);
    cancel.setEnabled(state.canCancel);
    status.setText(state.status);
    showTone(status, state.tone);
}

void ToolbarContent::resized()
{
    auto area = getLocalBounds().inset(margin);

    build.setBounds(area.removeFromLeft(buttonWidth));
    area.removeFromLeft(gap);
    cancel.setBounds(area.removeFromLeft(buttonWidth));
    area.removeFromLeft(gap * 2.f);

    if (executable.isVisible())
    {
        executable.setBounds(area.removeFromLeft(executableWidth));
        area.removeFromLeft(gap);
    }

    status.setBounds(area);
}

void ToolbarContent::paint(UI::Graphics& g)
{
    g.fillAll(getHostTheme().get(UI::ThemeKeys::background));
}

Toolbar::Toolbar()
{
    setGrabsFocusOnMouseDown(false);
}
} // namespace EmbeddedCompiler
