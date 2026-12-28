#pragma once

#include <eacp/Graphics/Graphics.h>

namespace MenuKeys
{
// Offers Command and this key to the menu bar, as AppKit does before a view gets
// them. False when no menu item takes them.
bool press(const std::string& key, bool shift = false);

// Sends the action of the item with this key to the window. A window that is not
// shown cannot be the key window, which is where press() would look.
bool sendAction(const std::string& key, eacp::Graphics::Window& window);
} // namespace MenuKeys
