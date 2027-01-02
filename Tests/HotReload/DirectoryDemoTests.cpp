#include "PluginFolder.h"

#include "../Window/Keys.h"
#include "Test View/TestView.h"

#include <DirectoryDemo/EditableFolder.h>
#include <EmbeddedCompiler/HotReload/PluginTarget.h>

using namespace nano;
using namespace eacp;

namespace KeyCode = eacp::Graphics::KeyCode;

namespace
{
using BuildState = EmbeddedCompiler::ReloadablePlugin::State;
using EditorState = ReloadDemo::SourceEditor::State;

const auto needsNoDisplay = []
{
    Apps::setHeadless(true);
    return true;
}();

constexpr auto viewSource = R"(
#include "TestView.h"
#include "parts/Number.h"
#include <eacp/Core/Plugins/ReloadableEntry.h>

using namespace eacp;

namespace
{
struct PluginView final : TestView
{
    int getNumber() const override { return getTens() + getOnes(); }
    const GPU::Device* getDevice() const override { return nullptr; }
    void render(GPU::Frame&) override {}
};

Graphics::View* makeView()
{
    return new PluginView;
}
} // namespace

EACP_RELOADABLE(makeView)
)";

// The first function is in the header, and is not in an unnamed namespace.
std::string headerWithTens(int tens)
{
    return "#pragma once\ninline int getTens() { return " + std::to_string(tens)
           + "; }\nint getOnes();\n";
}

std::string sourceWithOnes(const std::string& ones)
{
    return "#include \"parts/Number.h\"\nint getOnes() { return " + ones + "; }\n";
}

void runFor(Time::MS time)
{
    Threads::runEventLoopUntil([] { return false; }, time);
}

// A folder whose view has the number 11.
struct Project
{
    Project()
    {
        Files::writeFile(ones, sourceWithOnes("1"));
        Files::writeFile(header, headerWithTens(10));
        Files::writeFile(view, viewSource);
    }

    TemporaryFile root;
    FilePath path = root.path() / "a project";
    FilePath ones = path / "a first.cpp";
    FilePath view = path / "view.cpp";
    FilePath header = path / "parts" / "Number.h";
};

struct OpenDemo
{
    explicit OpenDemo(const FilePath& folder)
        : OpenDemo(DirectoryDemo::FirstFolder {folder, {}})
    {
    }

    explicit OpenDemo(const DirectoryDemo::FirstFolder& folder)
        : view(getSettings(), folder)
    {
    }

    EmbeddedCompiler::PluginSettings getSettings() const
    {
        auto settings = EmbeddedCompiler::getPluginSettings();
        settings.cacheDirectory = cache.path();
        return settings;
    }

    // The sample's view, which has no number.
    bool waitForStarter()
    {
        const auto wasBuilt = waitUntil(
            [&]
            {
                return view.demo
                       && view.demo->live.getPlugin().getState()
                              != BuildState::Building;
            });

        return wasBuilt && view.demo->live.getError().empty()
               && view.demo->live.getContent() != nullptr;
    }

    bool waitForNumber(int number)
    {
        const auto isShown = [&]
        {
            if (!view.demo)
                return false;

            const auto* shown =
                dynamic_cast<const TestView*>(view.demo->live.getContent());
            return shown != nullptr && shown->getNumber() == number;
        };

        const auto result = waitUntil(isShown);

        if (!result)
            LOG(view.getPanel().status.getText() + "\n"
                + view.getPanel().error.getText());

        return result;
    }

    bool waitForError(const std::string& part)
    {
        return waitUntil(
            [&]
            {
                const auto& error = view.getPanel().error;
                return error.isVisible() && contains(error.getText(), part);
            });
    }

    bool waitForNames(const Vector<std::string>& names)
    {
        return waitUntil([&] { return view.sidebar.root.names == names; });
    }

    // As a click on the row does.
    void click(const std::string& name)
    {
        const auto& names = view.sidebar.root.names;

        for (auto row = 0; row < names.size(); ++row)
            if (names[row] == name)
                view.sidebar.root.list.setSelectedRow(row, true);
    }

    std::string selected() const
    {
        const auto row = view.sidebar.root.list.getSelectedRow();
        return row < 0 ? "" : view.sidebar.root.names[row];
    }

    std::string shownState() { return view.getPanel().editorState.getText(); }

    void save() { view.editor->dispatchKeyEvent(Keys::shortcut(KeyCode::S)); }

    TemporaryFile cache {};
    DirectoryDemo::EditableFolder view;
};
} // namespace

auto tStarter = test("DirectoryDemo/theFirstLaunchWritesAFolderThatMakesAView") = []
{
    const auto root = TemporaryFile {};
    const auto starter = root.path() / "app data" / "My View";

    {
        auto demo = OpenDemo {DirectoryDemo::getFirstFolder({"app"}, starter)};
        check(demo.view.sidebar.root.names
              == Vector<std::string> {
                  "Flower.cpp", "Palette.cpp", "Shared/Palette.h"});
        check(demo.selected() == "Flower.cpp");
        check(demo.waitForStarter());

        demo.view.editor->setText("// mine\n" + demo.view.editor->text());
        demo.save();
    }

    auto demo = OpenDemo {DirectoryDemo::getFirstFolder({"app"}, starter)};
    check(demo.view.editor->text().starts_with("// mine\n"));
    check(demo.waitForStarter());
};

auto tNoStarter = test("DirectoryDemo/aFolderThatCannotBeWrittenIsExplained") = []
{
    const auto root = TemporaryFile {};
    Files::writeFile(root.path() / "file", "");

    auto demo = OpenDemo {
        DirectoryDemo::getFirstFolder({"app"}, root.path() / "file" / "My View")};

    const auto isExplained = [&]
    {
        const auto& error = demo.view.getPanel().error;
        return error.isVisible()
               && contains(error.getText(), "\"My View\" could not be made");
    };

    check(isExplained());
    check(!demo.view.demo);

    // Also after the folder was looked for again.
    runFor(Time::MS {1000});
    check(isExplained());
};

auto tNewFolder = test("DirectoryDemo/aNewFolderIsWrittenAndOpened") = []
{
    const auto project = Project {};
    const auto created = project.root.path() / "another view";
    auto demo = OpenDemo {project.path};
    check(demo.waitForNumber(11));

    auto& create = demo.view.sidebar.root.create;

    demo.view.askForNewFolder = [](const auto& onChosen) { onChosen(std::nullopt); };
    create.onClick();
    check(demo.view.sidebar.root.folder.getText() == "a project");
    check(demo.waitForNumber(11));

    // One with files is left as it is, and so is what the window shows.
    demo.view.askForNewFolder = [&](const auto& onChosen)
    { onChosen(project.path.str()); };
    create.onClick();
    check(contains(demo.shownState(), "\"a project\" already has files"));
    check(!Files::exists(project.path / "Flower.cpp"));
    check(demo.waitForNumber(11));

    demo.view.askForNewFolder = [&](const auto& onChosen)
    { onChosen(created.str()); };
    create.onClick();
    check(demo.view.sidebar.root.folder.getText() == "another view");
    check(demo.selected() == "Flower.cpp");
    check(demo.waitForStarter());
};

auto tNewFolderUnsaved = test("DirectoryDemo/aNewFolderWaitsForUnsavedText") = []
{
    const auto project = Project {};
    const auto created = project.root.path() / "another view";
    auto demo = OpenDemo {project.path};

    // Typed while the system asks.
    demo.view.askForNewFolder = [&](const auto& onChosen)
    {
        demo.view.editor->setText("// unsaved");
        onChosen(created.str());
    };

    const auto isKept = [&]
    {
        return demo.view.editor->text() == "// unsaved"
               && contains(demo.shownState(), "First save view.cpp")
               && !Files::exists(created);
    };

    demo.view.createFolder();
    check(isKept());

    auto asked = false;
    demo.view.askForNewFolder = [&](const auto&) { asked = true; };
    demo.view.createFolder();
    check(!asked);
    check(isKept());
};

auto tSave = test("DirectoryDemo/savingAnyFileReplacesTheView") = []
{
    const auto project = Project {};
    auto demo = OpenDemo {project.path};

    // The one that makes the view, though another is first.
    check(demo.selected() == "view.cpp");
    check(demo.view.editor->text() == viewSource);
    check(demo.waitForNumber(11));

    demo.click("parts/Number.h");
    check(demo.selected() == "parts/Number.h");
    demo.view.editor->setText(headerWithTens(20));
    demo.save();
    check(demo.view.editor->getState() == EditorState::saved);
    check(demo.waitForNumber(21));

    // By another program, and not the file in the editor.
    Files::writeFile(project.ones, sourceWithOnes("2"));
    check(demo.waitForNumber(22));
    check(demo.selected() == "parts/Number.h");
    check(TestView::liveCount == 1);

    const auto& plugin = demo.view.demo->live.getPlugin();
    const auto generation = plugin.getGeneration();
    Files::writeFile(project.path / "notes.txt", "no code");
    runFor(Time::MS {2000});
    check(plugin.getGeneration() == generation);
    check(plugin.getState() == BuildState::Loaded);
};

auto tErrors = test("DirectoryDemo/errorsAreShownUntilTheyAreFixed") = []
{
    const auto project = Project {};
    auto demo = OpenDemo {project.path};
    check(demo.waitForNumber(11));

    Files::writeFile(project.ones, sourceWithOnes("missing"));
    check(demo.waitForError("undeclared identifier 'missing'"));
    check(demo.waitForNumber(11));

    Files::writeFile(project.ones, sourceWithOnes("3"));
    check(demo.waitForNumber(13));
    check(!demo.view.getPanel().error.isVisible());

    Files::writeFile(project.view, "int nothing = 0;\n");
    check(demo.waitForError("EACP_RELOADABLE"));

    Files::writeFile(project.view, viewSource);
    check(waitUntil([&] { return !demo.view.getPanel().error.isVisible(); }));
    check(demo.waitForNumber(13));
};

auto tFiles = test("DirectoryDemo/addedAndRemovedFilesAreFollowed") = []
{
    const auto project = Project {};
    auto demo = OpenDemo {project.path};
    check(demo.waitForNumber(11));
    demo.click("parts/Number.h");

    const auto added = project.path / "b second.cpp";
    Files::writeFile(added, sourceWithOnes("5"));
    check(demo.waitForNames(
        {"a first.cpp", "b second.cpp", "view.cpp", "parts/Number.h"}));
    check(demo.selected() == "parts/Number.h");
    check(demo.waitForError("duplicate symbol"));

    Files::removeFile(project.ones);
    check(demo.waitForNames({"b second.cpp", "view.cpp", "parts/Number.h"}));
    check(demo.selected() == "parts/Number.h");
    check(demo.waitForNumber(15));

    // When the file in the editor goes, another one is opened.
    demo.click("b second.cpp");
    Files::moveFile(added, project.path / "c third.cpp");
    check(demo.waitForNames({"c third.cpp", "view.cpp", "parts/Number.h"}));
    check(demo.selected() == "view.cpp");
    check(demo.waitForNumber(15));
    check(TestView::liveCount == 1);
};

auto tUnsaved = test("DirectoryDemo/unsavedTextIsNeverReplaced") = []
{
    const auto project = Project {};
    const auto other = Project {};
    auto demo = OpenDemo {project.path};
    demo.click("a first.cpp");

    const auto unsaved = sourceWithOnes("4");
    demo.view.editor->setText(unsaved);

    const auto isKept = [&]
    {
        return demo.view.editor->text() == unsaved
               && demo.view.editor->getState() == EditorState::unsaved;
    };

    demo.click("view.cpp");
    check(isKept());
    check(demo.selected() == "a first.cpp");
    check(contains(demo.shownState(), "First save a first.cpp"));

    check(!demo.view.openFolder(other.path));
    check(isKept());

    auto asked = false;
    demo.view.askForFolder = [&](const auto&) { asked = true; };
    demo.view.chooseFolder();
    check(!asked);
    check(isKept());

    // Not even when its file is gone. Saving brings that back.
    Files::removeFile(project.ones);
    check(demo.waitForNames({"view.cpp", "parts/Number.h"}));
    check(isKept());
    check(demo.selected().empty());

    demo.save();
    check(demo.waitForNames({"a first.cpp", "view.cpp", "parts/Number.h"}));
    check(demo.selected() == "a first.cpp");
    check(demo.waitForNumber(14));

    demo.click("view.cpp");
    check(demo.selected() == "view.cpp");
    check(demo.view.editor->text() == viewSource);
};

auto tFolders = test("DirectoryDemo/anotherFolderReplacesTheFirst") = []
{
    const auto project = Project {};
    const auto other = Project {};
    Files::writeFile(other.header, headerWithTens(70));

    auto demo = OpenDemo {project.path};
    check(demo.waitForNumber(11));

    demo.view.askForFolder = [](const auto& onChosen) { onChosen(std::nullopt); };
    demo.view.sidebar.root.open.onClick();
    check(demo.waitForNumber(11));

    demo.view.askForFolder = [&](const auto& onChosen)
    { onChosen(other.path.str()); };
    demo.view.sidebar.root.open.onClick();
    check(demo.waitForNumber(71));
    check(TestView::liveCount == 1);

    // The editor is of the new folder, though the names are the same.
    demo.view.editor->setText("// other\n" + std::string {viewSource});
    demo.save();
    check(contains(Files::readFile(other.view), "// other"));
    check(Files::readFile(project.view) == viewSource);

    // While the last one is still compiled.
    check(demo.view.openFolder(project.path));
    check(demo.waitForNumber(11));
};

auto tEmpty = test("DirectoryDemo/anEmptyFolderWaitsForASource") = []
{
    const auto root = TemporaryFile {};
    const auto folder = root.path() / "empty";
    Files::createDirectories(folder);

    auto demo = OpenDemo {folder};
    check(!demo.view.demo);
    check(!demo.view.editor);
    check(demo.waitForError("no .cpp"));

    Files::writeFile(folder / "parts" / "Number.h", headerWithTens(30));
    Files::writeFile(folder / "ones.cpp", sourceWithOnes("3"));
    Files::writeFile(folder / "view.cpp", viewSource);
    check(demo.waitForNumber(33));
    check(demo.selected() == "view.cpp");
    check(!demo.view.getPanel().error.isVisible());

    Files::removeAll(folder);
    check(demo.waitForError("could not be read"));
    check(!demo.view.demo);
    check(!demo.view.editor);
    check(TestView::liveCount == 0);
};

auto tLayout = test("DirectoryDemo/allPartsFollowTheWindow") = []
{
    const auto project = Project {};
    auto demo = OpenDemo {project.path};

    demo.view.setBounds({0.f, 0.f, 1000.f, 500.f});
    demo.view.resized();

    const auto sidebar = demo.view.sidebar.getBounds();
    const auto editor = demo.view.editor->getBounds();
    const auto shown = demo.view.demo->getBounds();

    check(sidebar.w > 0.f && sidebar.h == 500.f);
    check(editor.x == sidebar.w && editor.w > 0.f && editor.h == 500.f);
    check(std::abs(shown.x - editor.x - editor.w) < 0.01f);
    check(std::abs(shown.x + shown.w - 1000.f) < 0.01f);

    // Also for the editor of another file.
    demo.click("a first.cpp");
    check(demo.view.editor->getBounds().w == editor.w);
};
