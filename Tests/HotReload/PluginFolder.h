#pragma once

#include <EmbeddedCompiler/HotReload/ReloadablePlugin.h>

#include <eacp/Core/Threads/EventLoop.h>
#include <eacp/Core/Utils/Files.h>
#include <eacp/Core/Utils/TemporaryFile.h>

#include <NanoTest/NanoTest.h>

#include <functional>
#include <string>

constexpr auto enoughForAnyBuild = eacp::Time::MS {60'000};

inline bool contains(const std::string& text, const std::string& part)
{
    return text.find(part) != std::string::npos;
}

inline bool waitUntil(const std::function<bool()>& condition)
{
    return eacp::Threads::runEventLoopUntil(condition, enoughForAnyBuild);
}

inline bool waitForState(const EmbeddedCompiler::ReloadablePlugin& plugin,
                         EmbeddedCompiler::ReloadablePlugin::State state)
{
    return waitUntil([&] { return plugin.getState() == state; });
}

// A plugin's source in a temporary folder, whose path has spaces.
struct PluginFolder
{
    PluginFolder() { eacp::Files::createDirectories(source.parentDirectory()); }

    void write(const std::string& text) const
    {
        eacp::Files::writeFile(source, text);
    }

    // body is that of getMessage().
    void writeFunction(const std::string& body) const
    {
        write("#include <EmbeddedCompiler/Plugin/Plugin.h>\n"
              "#include <stdexcept>\n"
              "std::string getMessage() { "
              + body
              + " }\n"
                "EMBEDDED_COMPILER_PLUGIN_TEXT(getMessage)\n");
    }

    void writeMessage(const std::string& literal) const
    {
        writeFunction("return " + literal + ";");
    }

    EmbeddedCompiler::PluginSettings settings() const
    {
        return {.compiler = EMBEDDED_COMPILER_APP,
                .arguments = {"-std=c++20",
                              "-I" PLUGIN_INCLUDE_DIRECTORY,
                              source.str()},
                .watchedFiles = {source}};
    }

    eacp::TemporaryFile root;
    eacp::FilePath source = root.path() / "a folder" / "the plugin.cpp";
};
