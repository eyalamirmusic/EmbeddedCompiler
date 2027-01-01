#include "EditableFolder.h"

#include <eacp/Core/Utils/Files.h>

namespace DirectoryDemo
{
using namespace eacp;

namespace
{
constexpr auto sidebarWidth = 260.f;
constexpr auto editorShare = 0.55f;

constexpr auto scanInterval = Time::MS {300};

// A scan of a big folder is not repeated before this many times what it took, for it
// holds up the window.
constexpr auto pausePerScan = 20.0;

Vector<FilePath> getFiles(const EmbeddedCompiler::SourceFolder& folder)
{
    auto files = folder.sources;

    for (const auto& header: folder.headers)
        files.push_back(header);

    return files;
}

Vector<std::string> getNames(const Vector<FilePath>& files, const FilePath& folder)
{
    auto names = Vector<std::string> {};

    for (const auto& file: files)
        names.push_back(file.relativeTo(folder).str());

    return names;
}

// The one that makes the view, as far as its text tells. The folder has sources.
FilePath getFirstToEdit(const EmbeddedCompiler::SourceFolder& folder)
{
    for (const auto& source: folder.sources)
        if (Files::readFile(source).find("EACP_RELOADABLE") != std::string::npos)
            return source;

    return folder.sources[0];
}
} // namespace

EditableFolder::EditableFolder(const EmbeddedCompiler::PluginSettings& settingsToUse,
                               const FirstFolder& folderToOpen)
    : askForFolder(
          [](const Apps::FileChosenCallback& onChosen)
          {
              auto options = Apps::FilePickerOptions {};
              options.title = "Open Folder";
              Apps::chooseDirectoryAsync(options, onChosen);
          })
    , askForNewFolder(
          [](const Apps::FileChosenCallback& onChosen)
          {
              auto options = Apps::FileSaveOptions {};
              options.title = "New Folder";
              options.suggestedName = "My View";
              Apps::chooseSaveFileAsync(options, onChosen);
          })
    , problem(UI::HostOptions {}, EmbeddedCompiler::PluginSettings {})
    , settings(settingsToUse)
    , timer([this] { checkFolder(); }, scanInterval)
{
    sidebar.setGrabsFocusOnMouseDown(false);
    sidebar.root.create.onClick = [this] { createFolder(); };
    sidebar.root.open.onClick = [this] { chooseFolder(); };
    sidebar.root.onSelected = [this](int row)
    {
        if (row >= 0 && !openFile(files[row]))
            selectEditedFile();
    };

    problem.root.errorShare = 1.f;
    problem.root.status.setText("Nothing to compile");

    addChildren({sidebar, problem});
    openFolder(folderToOpen.path);

    // Says more than that the folder is not there.
    if (!folderToOpen.error.empty())
        problem.root.showError(folderToOpen.error);
}

void EditableFolder::chooseFolder()
{
    if (refuseWhileUnsaved())
        return;

    askForFolder(
        [this](const std::optional<std::string>& path)
        {
            if (path)
                openFolder(*path);
        });
}

void EditableFolder::createFolder()
{
    if (refuseWhileUnsaved())
        return;

    askForNewFolder(
        [this](const std::optional<std::string>& path)
        {
            // The editor can be typed in while the system asks.
            if (!path || refuseWhileUnsaved())
                return;

            const auto error = writeStarter(*path);

            if (error.empty())
                openFolder(*path);
            else
                getPanel().showEditorState(error, true);
        });
}

bool EditableFolder::openFolder(const FilePath& path)
{
    if (refuseWhileUnsaved())
        return false;

    editor.reset();
    editedFile = {};
    lastScan = EmbeddedCompiler::scanSourceFolder(path);
    showFolder(lastScan);

    return true;
}

bool EditableFolder::openFile(const FilePath& file)
{
    if (file == editedFile)
        return true;

    if (refuseWhileUnsaved())
        return false;

    showEditor(file);
    return true;
}

bool EditableFolder::hasUnsavedText() const
{
    return editor && editor->file().isDirty();
}

bool EditableFolder::refuseWhileUnsaved()
{
    if (!hasUnsavedText())
        return false;

    getPanel().showEditorState("First save " + editedFile.fileName()
                                   + " (Cmd+S) or undo its changes",
                               true);

    return true;
}

// The plugin watches what is in the files, and this which files there are.
void EditableFolder::checkFolder()
{
    if (sinceScan.elapsedMilliseconds() < scanTime * pausePerScan)
        return;

    sinceScan.restart();
    const auto scan = EmbeddedCompiler::scanSourceFolder(folder.path);
    scanTime = sinceScan.elapsedMilliseconds();
    sinceScan.restart();

    // Only what two scans found, for some editors save by replacing the file.
    const auto isSettled = scan == lastScan;
    lastScan = scan;

    if (isSettled && scan != folder)
        showFolder(scan);
}

void EditableFolder::showFolder(const EmbeddedCompiler::SourceFolder& newFolder)
{
    folder = newFolder;
    files = getFiles(folder);
    sidebar.root.show(folder.path.fileName(), getNames(files, folder.path));

    // Unsaved text stays, also when its file is gone. Saving writes the file again.
    const auto keepsEditor = hasUnsavedText() || files.contains(editedFile);

    showDemo();

    if (keepsEditor)
        selectEditedFile();
    else if (!files.empty())
        showEditor(getFirstToEdit(folder));
    else
        editor.reset();

    if (!editor)
        editedFile = {};

    showEditorState();
    resized();
}

void EditableFolder::showDemo()
{
    demo.reset();

    if (folder.error.empty())
    {
        demo.emplace(EmbeddedCompiler::addSourceFolder(settings, folder));
        addSubview(*demo);
    }

    problem.root.showError(folder.error);
    problem.setVisible(!demo);
}

void EditableFolder::showEditor(const FilePath& file)
{
    editedFile = file;
    editor.emplace(file);
    editor->onTextChanged = [this] { showEditorState(); };
    addSubview(*editor);

    selectEditedFile();
    showEditorState();
    resized();
    editor->focus();
}

void EditableFolder::showEditorState()
{
    auto& panel = getPanel();

    panel.source.setText(editor ? editedFile.str() : folder.path.str());

    if (!editor)
    {
        panel.showEditorState("Add a C++ file, or open another folder", false);
        return;
    }

    const auto state = editor->getState();
    panel.showEditorState(ReloadDemo::describe(state),
                          state != ReloadDemo::SourceEditor::State::saved);
}

void EditableFolder::selectEditedFile()
{
    auto selected = -1;

    for (auto row = 0; row < files.size(); ++row)
        if (files[row] == editedFile)
            selected = row;

    sidebar.root.select(selected);
}

ReloadDemo::ReloadPanel& EditableFolder::getPanel()
{
    return demo ? demo->panel.root : problem.root;
}

void EditableFolder::resized()
{
    auto area = getLocalBounds();

    sidebar.setBounds(area.removeFromLeft(sidebarWidth));

    const auto editorArea = area.removeFromLeft(area.w * editorShare);

    if (editor)
        editor->setBounds(editorArea);

    if (demo)
        demo->setBounds(area);

    problem.setBounds(area);
}

void EditableFolder::keyDown(const Graphics::KeyEvent& event)
{
    if (editor
        && EmbeddedCompiler::getCommand(event) == EmbeddedCompiler::Command::save)
        editor->saveFile();
    else
        passKeyOn();
}

void* EditableFolder::nativeFocusTarget()
{
    return editor ? editor->getHandle() : View::nativeFocusTarget();
}
} // namespace DirectoryDemo
