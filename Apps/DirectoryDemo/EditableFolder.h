#pragma once

#include "FolderPanel.h"
#include "StarterFolder.h"

#include <EmbeddedCompiler/HotReload/SourceFolder.h>
#include <ReloadDemo/SourceEditor.h>
#include <ViewDemo/EditableViewDemo.h>

#include <eacp/Core/App/FilePicker.h>
#include <eacp/Core/Threads/Timer.h>

#include <functional>
#include <optional>
#include <string>

namespace DirectoryDemo
{
// The content of the window: the files of a folder, an editor for one of them, and the
// view that all of them make together. While the editor has unsaved text, it is not
// replaced: another file or folder is refused.
class EditableFolder final : public eacp::Graphics::View
{
public:
    // The settings name no sources.
    EditableFolder(const EmbeddedCompiler::PluginSettings& settingsToUse,
                   const FirstFolder& folderToOpen);

    // Asks for a folder and opens it.
    void chooseFolder();

    // Asks for the place and name of a new one, writes the starter there and opens it.
    void createFolder();

    // False when refused.
    bool openFolder(const eacp::FilePath& path);
    bool openFile(const eacp::FilePath& file);

    // Shows the folder's problem while there is no demo.
    [[nodiscard]] ReloadDemo::ReloadPanel& getPanel();

    void resized() override;
    void keyDown(const eacp::Graphics::KeyEvent& event) override;
    void* nativeFocusTarget() override;

    // The system's, unless a test replaces them.
    std::function<void(const eacp::Apps::FileChosenCallback&)> askForFolder;
    std::function<void(const eacp::Apps::FileChosenCallback&)> askForNewFolder;

    eacp::UI::HostFor<FolderPanel> sidebar;
    eacp::UI::HostFor<ReloadDemo::ReloadPanel> problem;

    // None until a folder with a C++ file is opened.
    std::optional<ReloadDemo::SourceEditor> editor;

    // None while the folder cannot be compiled.
    std::optional<ViewDemo::LiveViewPane> demo;

private:
    [[nodiscard]] bool hasUnsavedText() const;
    bool refuseWhileUnsaved();

    void checkFolder();
    void showFolder(const EmbeddedCompiler::SourceFolder& newFolder);
    void showDemo();
    void showEditor(const eacp::FilePath& file);
    void showEditorState();
    void selectEditedFile();

    EmbeddedCompiler::PluginSettings settings;
    EmbeddedCompiler::SourceFolder folder;
    EmbeddedCompiler::SourceFolder lastScan;
    eacp::Vector<eacp::FilePath> files;
    eacp::FilePath editedFile;

    eacp::Time::Stopwatch sinceScan;
    double scanTime = 0.0;
    eacp::Threads::Timer timer;
};
} // namespace DirectoryDemo
