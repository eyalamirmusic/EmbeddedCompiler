#pragma once

#include "ReloadablePlugin.h"

#ifndef EMBEDDED_COMPILER_PLUGIN_COMPILER
#error "This target needs embedded_compiler_add_hot_reload() in CMake"
#endif

namespace EmbeddedCompiler
{
// The plugin that embedded_compiler_add_hot_reload() gave this target. When CMake names no
// sources, they have to be added before these can be compiled.
inline PluginSettings getPluginSettings()
{
    return {.compiler = EMBEDDED_COMPILER_PLUGIN_COMPILER,
            .arguments = {"@" EMBEDDED_COMPILER_PLUGIN_ARGUMENTS},
            .watchedFiles = {EMBEDDED_COMPILER_PLUGIN_SOURCES}};
}
} // namespace EmbeddedCompiler
