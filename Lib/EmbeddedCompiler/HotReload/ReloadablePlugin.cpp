#include "ReloadablePlugin.h"

#include <EmbeddedCompiler/Build/PrivateFolder.h>
#include <EmbeddedCompiler/Plugin/Plugin.h>

#include <eacp/Core/Utils/Files.h>

namespace EmbeddedCompiler
{
using namespace eacp;

namespace
{
Processes::ProcessOptions makeCommand(const PluginSettings& settings,
                                      const FilePath& folder,
                                      const FilePath& module)
{
    auto options = Processes::ProcessOptions {};
    options.executable = Files::absolute(settings.compiler).str();
    options.noWindow = true;
    runInside(folder, options);

    if (!settings.launcher.empty())
    {
        options.arguments = settings.launcher;
        options.arguments.push_back(options.executable);
        options.executable = options.arguments.front();
        options.arguments.erase(options.arguments.begin());
    }

    // Hidden, or macOS would share inline functions between the host, the plugin and
    // the plugin's earlier generations.
    options.arguments.push_back("c++");
    options.arguments.push_back("-shared");
    options.arguments.push_back("-fvisibility=hidden");

#ifdef _WIN32
    // With -g, has a debugger open the copy of the PDB beside the loaded DLL. It would
    // otherwise lock the one that the next build writes.
    options.arguments.push_back("-Wl,-pdbaltpath:%_PDB%");
#endif

    for (const auto& argument: settings.arguments)
        options.arguments.push_back(argument);

    options.arguments.push_back("-o");
    options.arguments.push_back(module.str());

    return options;
}

Plugins::HotReloadLoop::Options makeLoopOptions(const PluginSettings& settings,
                                                const FilePath& folder)
{
    createPrivateFolder(folder);

    auto options = Plugins::HotReloadLoop::Options {};

#ifdef _WIN32
    // The copies are loaded from eacp's default folder. Windows cannot remove a loaded
    // file, so the last one can outlive this process, and the next one finds it there.
    options.modulePath = folder / "Plugin.dll";
#else
    options.modulePath = folder / "Plugin.so";
    options.stagingDirectory = folder / "Loaded";
#endif

    options.buildCommand = makeCommand(settings, folder, options.modulePath);
    options.sources.files = settings.watchedFiles;
    options.sources.pattern.clear();

    return options;
}

void receiveText(void* context, const char* text, std::size_t length) noexcept
{
    static_cast<std::string*>(context)->assign(text, length);
}
} // namespace

ReloadablePlugin::ReloadablePlugin(const PluginSettings& settings)
    : folder("-plugin")
    , loop(makeLoopOptions(settings, folder.path()))
{
    loop.onReloaded = [this](Plugins::ReloadableLibrary&) { finish({}); };
    loop.onLoadFailed = [this](const std::string& reason) { finish(reason); };
    loop.onBuildFailed = [this](const Plugins::BuildFailure& failure)
    { finish(failure.output.empty() ? failure.summary : failure.output); };

    loop.rebuild();

    // After rebuild(), so that nothing is called from inside the constructor.
    loop.onBuildStarted = [this] { onStateChanged(); };
}

void ReloadablePlugin::finish(const std::string& newError)
{
    error = newError;
    onStateChanged();
}

ReloadablePlugin::State ReloadablePlugin::getState() const
{
    return loop.getState();
}

std::string ReloadablePlugin::describeState() const
{
    return loop.describeState();
}

const std::string& ReloadablePlugin::getError() const
{
    return error;
}

int ReloadablePlugin::getGeneration() const
{
    return loop.getGeneration();
}

PluginText ReloadablePlugin::callText(const std::string& function)
{
    if (getGeneration() == 0)
        return {.text = "no plugin is loaded"};

    const auto symbol = PluginInterface::textFunctionPrefix + function;
    const auto call =
        loop.getLibrary().findFunction<PluginInterface::TextFunction>(symbol);

    if (call == nullptr)
        return {.text = "the plugin exports no function " + function};

    auto result = PluginText {};
    result.succeeded = call(&result.text, receiveText);

    return result;
}
} // namespace EmbeddedCompiler
