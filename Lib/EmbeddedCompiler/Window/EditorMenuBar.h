#pragma once

#include <eacp/Graphics/Graphics.h>

#include <string>

namespace EmbeddedCompiler
{
// For a window with a CodePane. On macOS it replaces the default menu bar, whose Edit
// menu would take the shortcuts that CodePane handles. Does nothing elsewhere.
void setEditorMenuBar(const std::string& appName, eacp::Graphics::Window& window);
} // namespace EmbeddedCompiler
