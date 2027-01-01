#pragma once

#include "ViewPane.h"

#include <EmbeddedCompiler/Window/CodePane.h>
#include <EmbeddedCompiler/Window/Toolbar.h>

namespace WebViewDemo
{
// All but the editor of a window that compiles a View in the browser: the toolbar, the View
// and its messages. While newer sources have errors, they are below the last View. Without
// a View they have all of the room. It is not a view itself: it adds its parts to the
// owner, which gives them bounds.
class LivePane
{
public:
    explicit LivePane(eacp::Graphics::View& owner);

    // Also while another build is running, which then ends.
    void build(const SourceFiles& files);
    void cancel();

    // Why there is nothing to build. Ends a build that is running.
    void showProblem(const std::string& text);

    // Of the View with its messages. The toolbar has its own.
    void setBounds(const eacp::Graphics::Rect& bounds);

    // The button of the toolbar, or the keys for saving while the View has the keyboard.
    std::function<void()> onBuild = [] {};

    EmbeddedCompiler::Toolbar toolbar;

    // The errors of the last build, or the warnings of a View that is shown.
    EmbeddedCompiler::CodePane messages;

private:
    void update(const ViewState& state);
    void showStatus(const std::string& text, EmbeddedCompiler::StatusTone tone);
    void showProgress(EmbeddedCompiler::BuildState state);

    // An empty text hides them.
    void showMessages(const std::string& text, const eacp::Graphics::Color& colour);
    void layOut();

    ViewPane viewPane;
    eacp::Graphics::Rect area;
    bool hasView = false;
};
} // namespace WebViewDemo
