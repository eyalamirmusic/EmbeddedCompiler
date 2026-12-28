#pragma once

#include "BuildState.h"

#include <eacp/UI/UI.h>

namespace EmbeddedCompiler
{
// A button that can be greyed out.
struct ToolbarButton final : eacp::UI::Component
{
    explicit ToolbarButton(const std::string& text);

    void setEnabled(bool shouldBeEnabled);
    bool isEnabled() const;

    void resized() override;
    void paintOverChildren(eacp::UI::Graphics& g) override;

    eacp::UI::Button button;

private:
    bool enabled = true;
};

struct ToolbarContent final : eacp::UI::Component
{
    ToolbarContent();

    void show(const BuildState& state);

    void resized() override;
    void paint(eacp::UI::Graphics& g) override;

    ToolbarButton build {"Build"};
    ToolbarButton cancel {"Cancel"};

    // Unchecked is a shared library.
    eacp::UI::Checkbox executable {"Executable"};

    eacp::UI::Label status;
};

// Leaves the keyboard focus where it is when clicked.
struct Toolbar final : eacp::UI::HostFor<ToolbarContent>
{
    static constexpr auto height = 44.f;

    Toolbar();
};
} // namespace EmbeddedCompiler
