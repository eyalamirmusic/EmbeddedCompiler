#pragma once

#include "Shortcuts.h"

#include <ECodeEditor/CodeEditorView.h>

#include <string_view>

namespace EmbeddedCompiler
{
// A code editor with the clipboard and undo shortcuts. It passes on the keys it has
// no use for, Command::build and Command::save among them.
class CodePane : public ecode::CodeEditorView
{
public:
    // Colours the text as C++. Without this it is plain.
    void highlightCpp();

    void keyDown(const eacp::Graphics::KeyEvent& event) override;

    // Commands that change the text do nothing while the pane is read-only.
    void run(Command command);

    // Adds to the end and scrolls there, also while the pane is read-only.
    void append(std::string_view text);

    void clear();

private:
    void runEdit(Command command);
    void paste();
};
} // namespace EmbeddedCompiler
