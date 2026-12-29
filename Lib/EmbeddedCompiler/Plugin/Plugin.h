#pragma once

// For the plugin's source. Only plain C types cross to the host, which can use another
// C++ library, so this header includes nothing but the standard library.

#include <cstddef>
#include <exception>
#include <string>
#include <string_view>

namespace EmbeddedCompiler::PluginInterface
{
// The text is valid only during the call.
using TextReceiver = void (*)(void* context,
                              const char* text,
                              std::size_t length) noexcept;

// Calls receive once: with the text and returning true, or with the reason that there
// is none and returning false.
using TextFunction = bool (*)(void* context, TextReceiver receive);

// Before the name of the function in the name of what the plugin exports.
inline constexpr auto textFunctionPrefix = "embeddedCompilerText_";

template <typename Function>
bool sendText(Function function, void* context, TextReceiver receive) noexcept
{
    const auto send = [&](std::string_view text)
    { receive(context, text.data(), text.size()); };

    try
    {
        const std::string text = function();
        send(text);
        return true;
    }
    catch (const std::exception& error)
    {
        send(error.what());
    }
    catch (...)
    {
        send("it threw something other than a std::exception");
    }

    return false;
}
} // namespace EmbeddedCompiler::PluginInterface

#ifdef _WIN32
#define EMBEDDED_COMPILER_PLUGIN_EXPORT __declspec(dllexport)
#else
#define EMBEDDED_COMPILER_PLUGIN_EXPORT __attribute__((visibility("default")))
#endif

// Exports a function without parameters that returns a std::string. Use it at global
// scope, after the function, whose name must be a plain one without a namespace.
#define EMBEDDED_COMPILER_PLUGIN_TEXT(function)                                     \
    extern "C" EMBEDDED_COMPILER_PLUGIN_EXPORT bool                                 \
        embeddedCompilerText_##function(                                            \
            void* context, EmbeddedCompiler::PluginInterface::TextReceiver receive) \
    {                                                                               \
        return EmbeddedCompiler::PluginInterface::sendText(                         \
            [] { return function(); }, context, receive);                           \
    }
