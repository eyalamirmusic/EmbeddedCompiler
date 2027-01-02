#pragma once

#include <EmbeddedCompiler/Build/CacheDirectory.h>

#include <eacp/Core/Plugins/HotReloadLoop.h>
#include <eacp/Core/Utils/TemporaryFile.h>

#include <functional>
#include <string>

namespace EmbeddedCompiler
{
struct PluginSettings
{
    // An EmbeddedCompiler executable.
    eacp::FilePath compiler;

    // For its c++ command, the plugin's sources among them. It runs in a temporary
    // folder: paths in them have to be absolute.
    eacp::Vector<std::string> arguments;

    // Saving one of these compiles the plugin again. They need not be all of its
    // sources, and may be headers.
    eacp::Vector<eacp::FilePath> watchedFiles;

    // Asked before a plugin replaces the last one. A text other than an empty one is
    // the reason to refuse it.
    eacp::Plugins::ReloadableLibrary::ValidateFunc validate =
        [](const eacp::Plugins::DynamicLibrary&) { return std::string {}; };

    // Keeps the results of compiling, which makes later times faster, also those of
    // the next start of the app. Empty for none.
    eacp::FilePath cacheDirectory = getDefaultCacheDirectory();
};

struct PluginText
{
    bool succeeded = false;

    // What the plugin's function returned, or why there is nothing.
    std::string text;
};

// A plugin that EmbeddedCompiler compiles when this is created, and again whenever a
// watched file changes. The plugin is loaded into this process, so one that crashes
// or hangs does the same to the host.
// Main thread only, and needs a running event loop.
class ReloadablePlugin
{
public:
    using State = eacp::Plugins::HotReloadLoop::State;

    explicit ReloadablePlugin(const PluginSettings& settings);

    // The latest build's. The plugin of the last one that succeeded stays loaded while
    // another is compiled, and when that fails.
    [[nodiscard]] State getState() const;

    // One line of text, for people.
    [[nodiscard]] std::string describeState() const;

    // The compiler's or the loader's whole message. Empty when the latest build to
    // finish was loaded.
    [[nodiscard]] const std::string& getError() const;

    // 0 until a plugin is loaded, and one more for each.
    [[nodiscard]] int getGeneration() const;

    // Calls a function that the plugin exports with EMBEDDED_COMPILER_PLUGIN_TEXT.
    [[nodiscard]] PluginText callText(const std::string& function);

    // Null when no plugin is loaded, or it exports no such function. Not to be called
    // once onStateChanged has reported another generation.
    template <typename Function>
    [[nodiscard]] Function findFunction(const std::string& name)
    {
        if (getGeneration() == 0)
            return nullptr;

        return loop.getLibrary().findFunction<Function>(name);
    }

    // Called from the event loop, and must not destroy the plugin.
    std::function<void()> onStateChanged = [] {};

private:
    void finish(const std::string& newError);

    // Before the loop, which has to let go of the files in it first.
    eacp::TemporaryFile folder;
    eacp::Plugins::HotReloadLoop loop;
    std::string error;
};
} // namespace EmbeddedCompiler
