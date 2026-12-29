#include <EmbeddedCompiler/Plugin/Plugin.h>

#include <eacp/Core/Utils/Format.h>

using namespace eacp;

// Change the text while PluginDemo runs, and save.
std::string getMessage()
{
    const auto parts = Strings::split("clang lld eacp", ' ');

    return Strings::format(
        "Hello from {} parts: {}", parts.size(), Strings::join(parts, ", "));
}

EMBEDDED_COMPILER_PLUGIN_TEXT(getMessage)
