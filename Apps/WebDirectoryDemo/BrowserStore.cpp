#include "BrowserStore.h"

#include <Miro/Reflect.h>

#include <emscripten/em_js.h>

#include <cstdlib>

EM_JS_DEPS(browser_store, "$UTF8ToString,$stringToNewUTF8");

// Access to localStorage itself throws where the browser does not allow it. Returns null
// for anything but a project.
EM_JS(char*, loadStoredProject, (const char* key), {
    try
    {
        const stored = localStorage.getItem(UTF8ToString(key));
        const files = JSON.parse(stored);
        const isProject = files !== null && typeof files === 'object'
            && !Array.isArray(files)
            && Object.values(files).every(text => typeof text === 'string');

        return isProject ? stringToNewUTF8(stored) : 0;
    }
    catch (error)
    {
        console.warn(error);
        return 0;
    }
});

EM_JS(bool, storeProject, (const char* key, const char* files), {
    try
    {
        localStorage.setItem(UTF8ToString(key), UTF8ToString(files));
        return true;
    }
    catch (error)
    {
        console.warn(error);
        return false;
    }
});

namespace WebDirectoryDemo
{
namespace
{
constexpr auto key = "EmbeddedCompiler.WebDirectoryDemo";
} // namespace

ProjectStore::Kind BrowserStore::getKind() const
{
    return Kind::browser;
}

ProjectStore::Place BrowserStore::getPlace() const
{
    if (isKept)
        return {"Kept in this browser"};

    return {"Not kept: no browser storage", true};
}

void BrowserStore::load(const std::function<void(const StoreContent&)>& onLoaded)
{
    auto* text = loadStoredProject(key);

    if (text == nullptr)
    {
        onLoaded({});
        return;
    }

    const auto files = Miro::createFromJSONString<Files>(text);
    std::free(text);
    onLoaded({files, {}});
}

void BrowserStore::save(const Project& project,
                        const std::function<void(const SaveResult&)>& onSaved)
{
    auto result = SaveResult {};
    isKept = storeProject(key, Miro::toJSONString(project.getFiles()).c_str());

    if (isKept)
        result.stored = project.getChanges();

    onSaved(result);
}
} // namespace WebDirectoryDemo
