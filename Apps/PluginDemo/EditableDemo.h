#pragma once

#include "DemoContent.h"

#include <ReloadDemo/EditableSource.h>

namespace PluginDemo
{
using ReloadDemo::SourceEditor;

// The content of the window: the plugin's source, and beside it what the plugin
// returns.
class EditableDemo final : public ReloadDemo::EditableSource
{
public:
    explicit EditableDemo(const EmbeddedCompiler::PluginSettings& settings);

    DemoView demo;
};
} // namespace PluginDemo
