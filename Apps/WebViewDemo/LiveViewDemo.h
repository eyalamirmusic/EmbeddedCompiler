#pragma once

#include "LivePane.h"

namespace WebViewDemo
{
// The content of the window, as in Apps/ViewDemo: the source of a View, and beside it the
// View.
class LiveViewDemo final : public eacp::Graphics::View
{
public:
    LiveViewDemo();

    void build();

    void resized() override;
    void keyDown(const eacp::Graphics::KeyEvent& event) override;
    void* nativeFocusTarget() override;

    EmbeddedCompiler::CodePane source;

private:
    LivePane live {*this};
};
} // namespace WebViewDemo
