#pragma once

#include <eacp/Graphics/Graphics.h>

namespace Keys
{
inline eacp::Graphics::KeyEvent plain(std::uint16_t keyCode,
                                      const std::string& characters = {})
{
    auto event = eacp::Graphics::KeyEvent {};
    event.keyCode = keyCode;
    event.characters = characters;
    event.charactersIgnoringModifiers = characters;
    return event;
}

inline eacp::Graphics::KeyEvent shortcut(std::uint16_t keyCode)
{
    auto event = plain(keyCode);

#if defined(__APPLE__)
    event.modifiers.command = true;
#else
    event.modifiers.control = true;
#endif

    return event;
}

inline eacp::Graphics::KeyEvent shiftShortcut(std::uint16_t keyCode)
{
    auto event = shortcut(keyCode);
    event.modifiers.shift = true;
    return event;
}
} // namespace Keys
