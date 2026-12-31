#include "Shortcuts.h"

namespace EmbeddedCompiler
{
namespace KeyCode = eacp::Graphics::KeyCode;

bool hasShortcutModifier(const eacp::Graphics::ModifierKeys& modifiers)
{
#if defined(__APPLE__)
    return modifiers.command && !modifiers.control && !modifiers.alt;
#elif defined(__EMSCRIPTEN__)
    return modifiers.command != modifiers.control && !modifiers.alt;
#else
    return modifiers.control && !modifiers.command && !modifiers.alt;
#endif
}

Command getCommand(const eacp::Graphics::KeyEvent& event)
{
    if (!hasShortcutModifier(event.modifiers))
        return Command::none;

    if (event.modifiers.shift)
        return event.keyCode == KeyCode::Z ? Command::redo : Command::none;

    switch (event.keyCode)
    {
        case KeyCode::B:
        case KeyCode::Return:
        case KeyCode::KeypadEnter:
            return Command::build;

        case KeyCode::S:
            return Command::save;

        case KeyCode::X:
            return Command::cut;

        case KeyCode::C:
            return Command::copy;

        case KeyCode::V:
            return Command::paste;

        case KeyCode::A:
            return Command::selectAll;

        case KeyCode::Z:
            return Command::undo;

        case KeyCode::Y:
            return Command::redo;

        default:
            return Command::none;
    }
}
} // namespace EmbeddedCompiler
