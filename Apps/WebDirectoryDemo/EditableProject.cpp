#include "EditableProject.h"

#include "BrowserStore.h"
#include "FolderStore.h"

#include <eacp/Core/App/Alert.h>

#include <emscripten/em_js.h>

#include <cmath>
#include <iterator>
#include <utility>

// The browser asks before it leaves or reloads the page.
EM_JS(void, setAsksBeforeLeaving, (bool asks), {
    onbeforeunload = asks ? event => event.preventDefault() : null;
});

namespace WebDirectoryDemo
{
using namespace eacp;
using EmbeddedCompiler::Command;

namespace
{
constexpr auto sidebarWidth = 260.f;
constexpr auto editorShare = 0.55f;

void confirm(const std::string& title,
             const std::string& message,
             const std::string& button,
             const std::function<void()>& onConfirmed)
{
    auto options = Apps::AlertOptions {};
    options.title = title;
    options.message = message;
    options.icon = Apps::AlertIcon::warning;
    options.buttons = {button, "Cancel"};
    options.defaultButton = 1;
    options.cancelButton = 1;

    Apps::showAlert(options,
                    [onConfirmed](int answer)
                    {
                        if (answer == 0)
                            onConfirmed();
                    });
}

void showError(const std::string& title, const std::string& message)
{
    auto options = Apps::AlertOptions {};
    options.title = title;
    options.message = message;
    options.icon = Apps::AlertIcon::warning;
    options.buttons = {"OK"};

    Apps::showAlert(options, [](int) {});
}

void loseUnsaved(const Project& project, const std::function<void()>& action)
{
    if (!project.hasUnsaved())
        action();
    else
        confirm("Lose your unsaved changes?",
                "The files marked with * have text that is not stored anywhere.",
                "Lose Changes",
                action);
}

std::string getDeleteMessage(ProjectStore::Kind kind)
{
    using Kind = ProjectStore::Kind;

    if (kind == Kind::folder)
        return "It is deleted from the folder on your computer, for good.";

    if (kind == Kind::copy)
        return "Only this copy goes. The file on your computer stays.";

    return "The file and its text are gone for good.";
}
} // namespace

EditableProject::EditableProject()
{
    source.highlightCpp();
    source.onTextChanged = [this] { textChanged(); };

    auto& panel = sidebar.root;
    panel.onAdd = [this](const std::string& path) { addFile(path); };
    panel.remove.onClick = [this] { deleteFile(); };
    panel.files.open.onClick = [this] { openFolder(); };

    panel.files.create.onClick = [this]
    {
        if (projectStore->getKind() == ProjectStore::Kind::browser)
            startAgain();
        else
            openBrowserProject();
    };

    panel.extra.onClick = [this]
    {
        if (projectStore->getKind() == ProjectStore::Kind::copy)
            downloadChanges();
        else
            createFolder();
    };

    panel.files.onSelected = [this](int row)
    {
        if (row >= 0)
            edit(std::next(project.getFiles().begin(), row)->first);
    };

    live.onBuild = [this] { save(); };

    addChildren({sidebar, source});
}

void EditableProject::open(std::shared_ptr<ProjectStore> storeToUse)
{
    projectStore = std::move(storeToUse);
    isSaving = false;
    savesAgain = false;
    conflictsWhileSaving = {};

    const auto kind = projectStore->getKind();
    sidebar.root.showKind(kind, canEditFolders());
    sidebar.root.showPlace(projectStore->getPlace());
    sidebar.root.showProblem({});
    live.toolbar.root.build.button.setText(
        kind == ProjectStore::Kind::copy ? "Build" : "Save");

    projectStore->load(
        [this](const StoreContent& content)
        {
            if (!content.files && content.error.empty())
            {
                showStarter();
                return;
            }

            const auto files = content.files.value_or(Files {});
            project = Project {files};
            project.setStored(files);
            edit(getFirstToEdit(files));
            build(files, content.error);
        });

    projectStore->watch([this](const StoreContent& content)
                        { onStoreChanged(content); });
}

void EditableProject::showStarter()
{
    project = Project {getStarterFiles()};
    edit(getFirstToEdit(project.getFiles()));
    save();
}

void EditableProject::save()
{
    store();
    build();
}

void EditableProject::store()
{
    // What is stored is only known after the save that is running.
    savesAgain = isSaving;

    if (isSaving)
        return;

    isSaving = true;
    projectStore->save(project,
                       [this](const SaveResult& result) { onSaved(result); });
}

void EditableProject::onSaved(const SaveResult& result)
{
    isSaving = false;
    const auto noticed = std::exchange(conflictsWhileSaving, {});
    project.setStored(result.stored);

    for (const auto& [path, text]: result.restored)
        project.setText(path, text);

    sidebar.root.showPlace(projectStore->getPlace());
    sidebar.root.showProblem(result.error);
    updateEditor();

    if (!result.conflicts.empty())
        showConflicts(result.conflicts);
    else if (!noticed.empty() && result.error.empty())
        showConflicts(noticed);
    else if (savesAgain && result.error.empty())
        store();

    if (!result.restored.empty())
    {
        edit(result.restored.begin()->first);
        build();
    }
}

void EditableProject::onStoreChanged(const StoreContent& content)
{
    if (!content.files)
    {
        live.showProblem(content.error);
        return;
    }

    const auto conflicts = project.takeStored(*content.files);
    updateEditor();

    if (!conflicts.empty())
    {
        showConflicts(conflicts);

        if (isSaving)
            conflictsWhileSaving = conflicts;
    }

    // Unsaved text waits for its save.
    build(project.getStored(), content.error);
}

void EditableProject::showConflicts(const Vector<std::string>& paths)
{
    const auto& path = paths[0];
    const auto isThere = project.getStored().contains(path);
    const auto others =
        paths.size() > 1 ? " and " + std::to_string(paths.size() - 1) + " more" : "";

    sidebar.root.showProblem((isThere ? "Changed on disk: " : "Deleted on disk: ")
                             + path + others + "\nSaving again "
                             + (isThere ? "overwrites it" : "writes yours"));
}

void EditableProject::build()
{
    build(project.getFiles(), {});
}

void EditableProject::build(const Files& files, const std::string& error)
{
    if (error.empty())
        live.build(files);
    else
        live.showProblem(error);
}

void EditableProject::openFolder()
{
    loseUnsaved(project,
                [this]
                {
                    const auto onChosen = [this, files = project.getFiles()](
                                              const ChosenFolder& chosen)
                    { openChosen(chosen, files); };

                    if (canEditFolders())
                        chooseFolder(onChosen);
                    else
                        chooseFolderToCopy(onChosen);
                });
}

void EditableProject::createFolder()
{
    loseUnsaved(project,
                [this]
                {
                    chooseNewFolder(getStarterFiles(),
                                    [this, files = project.getFiles()](
                                        const ChosenFolder& chosen)
                                    { openChosen(chosen, files); });
                });
}

void EditableProject::openChosen(const ChosenFolder& chosen,
                                 const Files& filesBefore)
{
    if (chosen.isCancelled)
        return;

    if (!chosen.error.empty())
    {
        showError("The folder was not opened", chosen.error);
        return;
    }

    const auto folder = std::make_shared<FolderStore>(
        chosen.content,
        canEditFolders() ? ProjectStore::Kind::folder : ProjectStore::Kind::copy);
    const auto openIt = [this, folder] { open(folder); };

    // The editor can be typed in while the browser reads the folder.
    if (project.getFiles() == filesBefore)
        openIt();
    else
        loseUnsaved(project, openIt);
}

void EditableProject::openBrowserProject()
{
    loseUnsaved(project, [this] { open(std::make_shared<BrowserStore>()); });
}

void EditableProject::downloadChanges()
{
    auto files = Files {};

    for (const auto& [path, text]: project.getChanges())
        if (text)
            files[path] = *text;

    if (files.empty())
    {
        sidebar.root.showProblem("There are no changes to download");
        return;
    }

    download("Changes", files);
    project.setStored(project.getChanges());
    sidebar.root.showProblem({});
    showFiles();
}

void EditableProject::addFile(std::string path)
{
    auto problem = projectStore->checkNewFile(path);

    if (problem.empty())
        problem = project.add(path);

    sidebar.root.showProblem(problem);

    if (!problem.empty())
        return;

    sidebar.root.name.setText({});
    edit(path);
    save();
}

void EditableProject::deleteFile()
{
    if (editedFile.empty())
        return;

    confirm("Delete " + editedFile + "?",
            getDeleteMessage(projectStore->getKind()),
            "Delete",
            [this, path = editedFile, store = projectStore]
            {
                // Others can have changed what is open since.
                if (store != projectStore || !project.getFiles().contains(path))
                    return;

                project.remove(path);

                if (path == editedFile)
                    edit(getFirstToEdit(project.getFiles()));

                save();
            });
}

void EditableProject::startAgain()
{
    confirm("Start a new project?",
            "It replaces all files of this one. Your changes are gone for good.",
            "New Project",
            [this] { showStarter(); });
}

void EditableProject::edit(const std::string& path)
{
    const auto& files = project.getFiles();
    const auto file = files.find(path);
    const auto text = file != files.end() ? file->second : std::string {};

    // Before the editor tells of its new text.
    editedFile = path;

    source.setReadOnly(path.empty());
    source.setText(text);
    source.editorWidget().scrollToTopLine(0);
    source.editorWidget().scrollToLeftColumn(0);
    source.editorWidget().wake();
    source.focus();
    showFiles();
}

void EditableProject::updateEditor()
{
    const auto file = project.getFiles().find(editedFile);

    if (file == project.getFiles().end())
    {
        if (!editedFile.empty() || !project.getFiles().empty())
            edit(getFirstToEdit(project.getFiles()));

        return;
    }

    if (file->second != source.text())
    {
        auto& widget = source.editorWidget();
        const auto caret = widget.editor().cursor().head;
        const auto line = widget.topVisibleLine();

        source.setText(std::string {file->second});
        widget.editor().placeCaret(caret);
        widget.scrollToTopLine(line);
        widget.wake();
    }

    showFiles();
}

void EditableProject::textChanged()
{
    if (editedFile.empty())
        return;

    const auto wasUnsaved = project.isUnsaved(editedFile);
    project.setText(editedFile, source.text());

    if (project.isUnsaved(editedFile) != wasUnsaved)
        showFiles();
}

void EditableProject::showFiles()
{
    auto names = Vector<std::string> {};
    auto selected = -1;

    for (const auto& [path, text]: project.getFiles())
    {
        if (path == editedFile)
            selected = names.size();

        names.push_back(project.isUnsaved(path) ? path + " *" : path);
    }

    auto& list = sidebar.root.files;
    list.show(list.folder.getText(), names);
    list.select(selected);
    setAsksBeforeLeaving(project.hasUnsaved());
}

void EditableProject::resized()
{
    auto area = getLocalBounds();

    live.toolbar.setBounds(area.removeFromTop(EmbeddedCompiler::Toolbar::height));
    sidebar.setBounds(area.removeFromLeft(sidebarWidth));
    source.setBounds(area.removeFromLeft(std::round(area.w * editorShare)));
    live.setBounds(area);
}

void EditableProject::keyDown(const Graphics::KeyEvent& event)
{
    const auto command = EmbeddedCompiler::getCommand(event);

    if (command != Command::build && command != Command::save)
        passKeyOn();
    else if (!event.isRepeat)
        save();
}

void* EditableProject::nativeFocusTarget()
{
    return source.getHandle();
}
} // namespace WebDirectoryDemo
