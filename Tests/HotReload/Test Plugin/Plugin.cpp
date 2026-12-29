#include <Name.h>

#include <EmbeddedCompiler/Plugin/Plugin.h>

extern "C" const char* getLibraryText();

std::string getDefinition()
{
    return TEXT;
}

std::string getHeaderText()
{
    return name;
}

std::string getLinkedText()
{
    return getLibraryText();
}

EMBEDDED_COMPILER_PLUGIN_TEXT(getDefinition)
EMBEDDED_COMPILER_PLUGIN_TEXT(getHeaderText)
EMBEDDED_COMPILER_PLUGIN_TEXT(getLinkedText)
