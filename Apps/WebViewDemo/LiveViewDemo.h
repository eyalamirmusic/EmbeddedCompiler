#pragma once

#include "ViewPane.h"

#include <EmbeddedCompiler/Window/CodePane.h>
#include <EmbeddedCompiler/Window/Toolbar.h>

namespace WebViewDemo
{
// The content of the window, as in Apps/ViewDemo: the source of a View, and beside it the
// View. While a newer source has errors, they are below the last View. Without a View they
// have all of the room.
class LiveViewDemo final : public eacp::Graphics::View
{
public:
    LiveViewDemo();

    // Also while another build is running, which then ends.
    void build();
    void cancel();

    void resized() override;
    void keyDown(const eacp::Graphics::KeyEvent& event) override;
    void* nativeFocusTarget() override;

    EmbeddedCompiler::Toolbar toolbar;
    EmbeddedCompiler::CodePane source;

    // The errors of the last build, or the warnings of a View that is shown.
    EmbeddedCompiler::CodePane messages;

private:
    void update(const ViewState& state);
    void showStatus(const std::string& text, EmbeddedCompiler::StatusTone tone);
    void showProgress(EmbeddedCompiler::BuildState state);

    // An empty text hides them.
    void showMessages(const std::string& text, const eacp::Graphics::Color& colour);

    ViewPane viewPane;
    bool hasView = false;
};
} // namespace WebViewDemo
