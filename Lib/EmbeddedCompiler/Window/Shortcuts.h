#pragma once

#include <eacp/Graphics/Graphics.h>

namespace EmbeddedCompiler
{
enum class Command
{
    none,
    build,
    save,
    cut,
    copy,
    paste,
    selectAll,
    undo,
    redo
};

// Command on macOS, Control elsewhere.
bool hasShortcutModifier(const eacp::Graphics::ModifierKeys& modifiers);

Command getCommand(const eacp::Graphics::KeyEvent& event);
} // namespace EmbeddedCompiler
