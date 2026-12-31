#pragma once

#include "ReloadablePlugin.h"

#ifndef EMBEDDED_COMPILER_PLUGIN_COMPILER
#error "This target needs embedded_compiler_add_hot_reload() in CMake"
#endif

namespace EmbeddedCompiler
{
// The plugin that embedded_compiler_add_hot_reload() gave this target.
inline PluginSettings getPluginSettings()
{
    auto settings =
        PluginSettings {.compiler = EMBEDDED_COMPILER_PLUGIN_COMPILER,
                        .arguments = {"@" EMBEDDED_COMPILER_PLUGIN_ARGUMENTS},
                        .watchedFiles = {EMBEDDED_COMPILER_PLUGIN_SOURCES}};

#ifdef EMBEDDED_COMPILER_PLUGIN_HEADER
    settings.launcher = {EMBEDDED_COMPILER_PLUGIN_CMAKE,
                         "-Dheader=" EMBEDDED_COMPILER_PLUGIN_HEADER,
                         "-Dflags=" EMBEDDED_COMPILER_PLUGIN_FLAGS,
                         "-P",
                         EMBEDDED_COMPILER_PLUGIN_SCRIPT,
                         "--"};
#endif

    return settings;
}
} // namespace EmbeddedCompiler
