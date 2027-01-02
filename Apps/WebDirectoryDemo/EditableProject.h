#pragma once

#include "FolderAccess.h"
#include "ProjectPanel.h"
#include "ProjectStore.h"

#include <WebViewDemo/LivePane.h>

#include <memory>

namespace WebDirectoryDemo
{
// The content of the window: the files of a project, an editor for one of them, and the
// view that all of them make together. Each file keeps its unsaved text while another one
// is edited. All that changes the project stores all of it and builds it, and so does what
// others change where it is stored.
class EditableProject final : public eacp::Graphics::View
{
public:
    EditableProject();

    // Shows the project of the store. One that has none gets the starter.
    void open(std::shared_ptr<ProjectStore> storeToUse);

    void save();

    // Takes a copy, for it empties the field that the path comes from.
    void addFile(std::string path);

    // These ask first.
    void deleteFile();
    void startAgain();

    // These ask first if there is unsaved text, which would be gone.
    void openFolder();
    void createFolder();
    void openBrowserProject();

    // Of a copy.
    void downloadChanges();

    void resized() override;
    void keyDown(const eacp::Graphics::KeyEvent& event) override;
    void* nativeFocusTarget() override;

    eacp::UI::HostFor<ProjectPanel> sidebar;
    EmbeddedCompiler::CodePane source;

private:
    void store();
    void onSaved(const SaveResult& result);
    void onStoreChanged(const StoreContent& content);
    void build();
    void build(const Files& files, const std::string& error);
    void openChosen(const ChosenFolder& chosen, const Files& filesBefore);
    void showFiles();
    void showConflicts(const eacp::Vector<std::string>& paths);
    void showStarter();
    void edit(const std::string& path);

    // After the project's files were changed by others.
    void updateEditor();
    void textChanged();

    std::shared_ptr<ProjectStore> projectStore;
    Project project;

    bool isSaving = false;
    bool savesAgain = false;

    // Found while a save was running. The next one would overwrite these files, and has to
    // be asked for after that is said.
    eacp::Vector<std::string> conflictsWhileSaving;

    // Empty while there is no file.
    std::string editedFile;

    WebViewDemo::LivePane live {*this};
};
} // namespace WebDirectoryDemo
