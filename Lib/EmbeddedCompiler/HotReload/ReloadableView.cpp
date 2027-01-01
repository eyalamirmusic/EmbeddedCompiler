#include "ReloadableView.h"

#include <eacp/Core/Plugins/ReloadableEntry.h>

#include <exception>
#include <string_view>

namespace EmbeddedCompiler
{
using namespace eacp;

namespace
{
using ViewFactory = Graphics::View* (*) ();
using TableFunction = const Plugins::ReloadableTable* (*) ();

ViewFactory findFactory(TableFunction getTable)
{
    if (getTable == nullptr)
        return nullptr;

    const auto wanted =
        std::string_view {Plugins::ReloadableEntry::of(ViewFactory {}).signature};
    const auto& table = *getTable();

    for (auto index = 0; index < table.count; ++index)
        if (wanted == table.entries[index].signature)
            return reinterpret_cast<ViewFactory>(table.entries[index].function);

    return nullptr;
}

std::string refuseWithoutFactory(const Plugins::DynamicLibrary& library)
{
    const auto getTable =
        library.findFunction<TableFunction>(Plugins::reloadableTableSymbol);

    if (findFactory(getTable) != nullptr)
        return {};

    return "the plugin has no EACP_RELOADABLE() with a function that takes nothing and "
           "returns an eacp::Graphics::View*";
}

PluginSettings withFactoryCheck(PluginSettings settings)
{
    settings.validate = refuseWithoutFactory;
    return settings;
}
} // namespace

ReloadableView::ReloadableView(const PluginSettings& settings)
    : plugin(withFactoryCheck(settings))
{
    addChildren({content});
    plugin.onStateChanged = [this] { pluginChanged(); };
}

Graphics::View* ReloadableView::getContent()
{
    return content.get();
}

const ReloadablePlugin& ReloadableView::getPlugin() const
{
    return plugin;
}

const std::string& ReloadableView::getError() const
{
    return plugin.getError().empty() ? factoryError : plugin.getError();
}

void ReloadableView::resized()
{
    content.setBounds(getLocalBounds());
}

void ReloadableView::pluginChanged()
{
    if (plugin.getGeneration() != contentGeneration)
        replaceContent();

    onStateChanged();
}

// The old image is still loaded here, and is unloaded when the event loop is next idle.
// The old view goes in any case, as its code does.
void ReloadableView::replaceContent()
{
    contentGeneration = plugin.getGeneration();
    factoryError.clear();
    content.clear();

    const auto factory = findFactory(
        plugin.findFunction<TableFunction>(Plugins::reloadableTableSymbol));

    try
    {
        content.set(OwningPointer<Graphics::View> {factory()});

        if (content.get() == nullptr)
            factoryError = "the plugin's factory returned no view";
    }
    catch (const std::exception& e)
    {
        factoryError = std::string {"the plugin's factory threw: "} + e.what();
    }
    catch (...)
    {
        factoryError = "the plugin's factory threw";
    }

    resized();
}
} // namespace EmbeddedCompiler
