#include "FolderAccess.h"

#include <Miro/Reflect.h>

#include <emscripten/em_js.h>
#include <emscripten/emscripten.h>

EM_JS_DEPS(folder_access, "$UTF8ToString,$callUserCallback,$stringToNewUTF8,free");

EM_JS(bool, canEditFoldersInBrowser, (), { return folderAccess.canEdit(); });

// Starts at once, for the browser shows its dialogs only while a click counts.
EM_JS(void, callFolderAccess, (const char* name, const char* argument, int request), {
    folderAccess[UTF8ToString(name)](JSON.parse(UTF8ToString(argument)), answer =>
        callUserCallback(() => {
            const text = stringToNewUTF8(JSON.stringify(answer));
            _receiveFolderAnswer(request, text);
            _free(text);
        }));
});

EM_JS(void, closeFolderInBrowser, (int folder), { folderAccess.close(folder); });

MIRO_REFLECT_EXTERNAL(EmbeddedCompiler::SourceFolderCounts, files, sources, entries)

MIRO_REFLECT_EXTERNAL(WebDirectoryDemo::FolderContent,
                      folder,
                      name,
                      files,
                      isComplete,
                      counts,
                      readError,
                      canSave)

MIRO_REFLECT_EXTERNAL(WebDirectoryDemo::ChosenFolder, isCancelled, error, content)
MIRO_REFLECT_EXTERNAL(WebDirectoryDemo::SavedFile, path, text, state, message)
MIRO_REFLECT_EXTERNAL(WebDirectoryDemo::SavedFolder, canSave, files)

namespace WebDirectoryDemo
{
namespace
{
struct Rules
{
    int maxFiles = EmbeddedCompiler::maxSourceFolderFiles;
    int maxEntries = EmbeddedCompiler::maxSourceFolderEntries;
    std::string sourceExtensions = EmbeddedCompiler::sourceExtensions;
    std::string headerExtensions = EmbeddedCompiler::headerExtensions;
    std::string cmakeFilesFolder = EmbeddedCompiler::cmakeFilesFolder;
    std::string cmakeCacheFile = EmbeddedCompiler::cmakeCacheFile;

    MIRO_REFLECT(maxFiles,
                 maxEntries,
                 sourceExtensions,
                 headerExtensions,
                 cmakeFilesFolder,
                 cmakeCacheFile)
};

struct OpenRequest
{
    int id = 0;
    Rules rules;
    Files starter;

    MIRO_REFLECT(id, rules, starter)
};

struct WatchRequest
{
    int folder = 0;

    MIRO_REFLECT(folder)
};

struct Change
{
    std::string path;
    std::optional<std::string> before;
    std::optional<std::string> after;

    MIRO_REFLECT(path, before, after)
};

struct SaveRequest
{
    int folder = 0;
    std::vector<Change> changes;

    MIRO_REFLECT(folder, changes)
};

struct DownloadRequest
{
    std::string name;
    Files files;

    MIRO_REFLECT(name, files)
};

struct Receiver
{
    // 0 for none.
    int folder = 0;
    std::function<void(const std::string&)> receive;
};

std::map<int, Receiver> receivers;
int lastRequest = 0;

template <typename Answer>
std::function<void(const std::string&)>
    parseFor(const std::function<void(const Answer&)>& receive)
{
    return [receive](const std::string& text)
    { receive(Miro::createFromJSONString<Answer>(text)); };
}

int addReceiver(const Receiver& receiver)
{
    receivers[++lastRequest] = receiver;
    return lastRequest;
}

template <typename Request>
void call(const char* name, const Request& argument, int request)
{
    callFolderAccess(name, Miro::toJSONString(argument).c_str(), request);
}

// The folder gets the number of the request.
void open(const char* name, const Files& starter, const OnFolderChosen& onChosen)
{
    const auto request = addReceiver({0, parseFor(onChosen)});
    call(name, OpenRequest {request, {}, starter}, request);
}
} // namespace

bool canEditFolders()
{
    return canEditFoldersInBrowser();
}

void chooseFolder(const OnFolderChosen& onChosen)
{
    open("open", {}, onChosen);
}

void chooseNewFolder(const Files& starter, const OnFolderChosen& onChosen)
{
    open("create", starter, onChosen);
}

void chooseFolderToCopy(const OnFolderChosen& onChosen)
{
    open("copy", {}, onChosen);
}

void saveFolder(int folder,
                const Changes& changes,
                const Files& stored,
                const std::function<void(const SavedFolder&)>& onSaved)
{
    auto request = SaveRequest {folder, {}};

    for (const auto& [path, text]: changes)
    {
        const auto before = stored.find(path);
        auto& change = request.changes.emplace_back(Change {path, {}, text});

        if (before != stored.end())
            change.before = before->second;
    }

    call("save", request, addReceiver({folder, parseFor(onSaved)}));
}

void watchFolder(int folder,
                 const std::function<void(const FolderContent&)>& onChanged)
{
    call("watch", WatchRequest {folder}, addReceiver({folder, parseFor(onChanged)}));
}

void closeFolder(int folder)
{
    std::erase_if(receivers,
                  [folder](const auto& receiver)
                  { return receiver.second.folder == folder; });
    closeFolderInBrowser(folder);
}

void download(const std::string& name, const Files& files)
{
    call("download", DownloadRequest {name, files}, 0);
}
} // namespace WebDirectoryDemo

extern "C" EMSCRIPTEN_KEEPALIVE void receiveFolderAnswer(int request,
                                                         const char* text)
{
    using namespace WebDirectoryDemo;

    const auto receiver = receivers.find(request);

    if (receiver == receivers.end())
        return;

    // It can close the folder, and so remove itself.
    const auto receive = receiver->second.receive;
    receive(text);
}
