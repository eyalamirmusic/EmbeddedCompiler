#include "PluginFolder.h"

#include "../Window/Keys.h"

#include <PluginDemo/EditableDemo.h>

#include <filesystem>

using namespace nano;
using namespace eacp;

namespace KeyCode = eacp::Graphics::KeyCode;

namespace
{
using State = PluginDemo::SourceEditor::State;

// DemoContentTests.cpp sets up the process to need no display.
struct OpenDemo
{
    OpenDemo() { check(waitForMessage("A")); }

    static PluginFolder makeFolder()
    {
        auto folder = PluginFolder {};
        folder.writeMessage("\"A\"");
        return folder;
    }

    bool waitForMessage(const std::string& text) const
    {
        return waitUntil([&] { return view.demo.root.message.getText() == text; });
    }

    bool waitForState(State state) const
    {
        return waitUntil([&] { return view.editor.getState() == state; });
    }

    std::string shownState() const { return view.demo.root.editorState.getText(); }
    std::string fileText() const { return Files::readFile(folder.source); }

    void type() { view.editor.dispatchKeyEvent(Keys::plain(KeyCode::X, "x")); }
    void save() { view.editor.dispatchKeyEvent(Keys::shortcut(KeyCode::S)); }

    void replaceInEditor(const std::string& from, const std::string& to)
    {
        auto text = view.editor.text();
        text.replace(text.find(from), from.size(), to);
        view.editor.setText(text);
    }

    PluginFolder folder = makeFolder();
    PluginDemo::EditableDemo view {folder.settings()};
};
} // namespace

auto tSave = test("PluginDemo/savingInTheEditorReloadsThePlugin") = []
{
    auto demo = OpenDemo {};
    check(demo.view.editor.text() == demo.fileText());
    check(demo.view.editor.getState() == State::saved);

    const auto textBefore = demo.fileText();
    demo.replaceInEditor("\"A\"", "\"B\"");
    check(demo.view.editor.getState() == State::unsaved);
    check(contains(demo.shownState(), "Unsaved changes"));
    check(demo.fileText() == textBefore);

    demo.save();
    check(demo.view.editor.getState() == State::saved);
    check(!contains(demo.shownState(), "Unsaved changes"));
    check(contains(demo.fileText(), "\"B\""));
    check(demo.waitForMessage("B"));

    // By now the watcher has seen the save.
    demo.type();
    check(demo.view.editor.getState() == State::unsaved);
};

auto tUndo = test("PluginDemo/undoingAllChangesLeavesNothingToSave") = []
{
    auto demo = OpenDemo {};

    demo.type();
    check(demo.view.editor.getState() == State::unsaved);

    demo.view.editor.dispatchKeyEvent(Keys::shortcut(KeyCode::Z));
    check(demo.view.editor.getState() == State::saved);
};

auto tExternal = test("PluginDemo/editorShowsChangesByOthers") = []
{
    auto demo = OpenDemo {};

    demo.folder.writeMessage("\"from outside\"");
    check(waitUntil([&]
                    { return contains(demo.view.editor.text(), "from outside"); }));

    check(demo.view.editor.getState() == State::saved);
    check(demo.view.editor.text() == demo.fileText());
    check(demo.waitForMessage("from outside"));
};

auto tConflict = test("PluginDemo/changesByOthersDoNotReplaceUnsavedText") = []
{
    auto demo = OpenDemo {};
    demo.replaceInEditor("\"A\"", "\"mine\"");
    const auto mine = demo.view.editor.text();

    demo.folder.writeMessage("\"from outside\"");
    check(demo.waitForState(State::changedOnDisk));
    check(contains(demo.shownState(), "changed on disk"));
    check(demo.view.editor.text() == mine);
    check(demo.waitForMessage("from outside"));

    demo.save();
    check(demo.view.editor.getState() == State::saved);
    check(demo.fileText() == mine);
    check(demo.waitForMessage("mine"));
};

auto tUnseen = test("PluginDemo/firstSaveDoesNotOverwriteAnUnseenChange") = []
{
    auto demo = OpenDemo {};
    demo.replaceInEditor("\"A\"", "\"mine\"");

    // The watcher has had no time to see it.
    demo.folder.writeMessage("\"from outside\"");
    demo.save();

    check(demo.view.editor.getState() == State::changedOnDisk);
    check(contains(demo.view.editor.text(), "mine"));
    check(contains(demo.fileText(), "from outside"));
};

auto tFailedSave = test("PluginDemo/failedSaveKeepsTheText") = []
{
    auto demo = OpenDemo {};
    demo.replaceInEditor("\"A\"", "\"mine\"");
    const auto mine = demo.view.editor.text();
    const auto directory = demo.folder.source.parentDirectory();

    // Saving creates a missing folder, but not in place of a file.
    std::filesystem::remove_all(directory.str());
    Files::writeFile(directory, "");
    demo.save();
    check(demo.view.editor.getState() == State::saveFailed);
    check(contains(demo.shownState(), "Could not save"));
    check(demo.view.editor.text() == mine);

    std::filesystem::remove(directory.str());
    demo.save();
    check(demo.view.editor.getState() == State::saved);
    check(demo.fileText() == mine);
};

auto tMissingSource = test("PluginDemo/editorWaitsForAMissingFile") = []
{
    auto folder = PluginFolder {};
    auto view = PluginDemo::EditableDemo {folder.settings()};
    check(view.editor.getState() == State::notOpened);
    check(view.editor.isReadOnly());

    folder.writeMessage("\"A\"");
    check(waitUntil([&] { return view.editor.getState() == State::saved; }));
    check(!view.editor.isReadOnly());
    check(contains(view.editor.text(), "\"A\""));
};
