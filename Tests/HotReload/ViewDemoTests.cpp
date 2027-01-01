#include "PluginFolder.h"

#include "../Window/Keys.h"
#include "Test View/TestView.h"

#include <EmbeddedCompiler/HotReload/PluginTarget.h>
#include <ViewDemo/EditableViewDemo.h>

using namespace nano;
using namespace eacp;

namespace KeyCode = eacp::Graphics::KeyCode;

namespace
{
using EditorState = ReloadDemo::SourceEditor::State;

const auto needsNoDisplay = []
{
    Apps::setHeadless(true);
    return true;
}();

constexpr auto viewSource = R"(
#include "TestView.h"
#include <eacp/Core/Plugins/ReloadableEntry.h>

#include <stdexcept>

using namespace eacp;

namespace
{
struct PluginView final : TestView
{
    int getNumber() const override { return 1; }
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

std::string
    replaced(std::string text, const std::string& from, const std::string& to)
{
    const auto position = text.find(from);
    check(position != std::string::npos);

    if (position != std::string::npos)
        text.replace(position, from.size(), to);

    return text;
}

struct OpenDemo
{
    EmbeddedCompiler::PluginSettings writeSource() const
    {
        auto result = EmbeddedCompiler::getPluginSettings();
        result.cacheDirectory = cache.path();
        Files::writeFile(result.watchedFiles[0], viewSource);
        return result;
    }

    void saveWith(const std::string& from, const std::string& to)
    {
        view.editor.setText(replaced(view.editor.text(), from, to));
        check(view.editor.getState() == EditorState::unsaved);

        view.editor.dispatchKeyEvent(Keys::shortcut(KeyCode::S));
        check(view.editor.getState() == EditorState::saved);
    }

    const Graphics::View* content() { return view.demo.live.getContent(); }

    bool waitForNumber(int number)
    {
        return waitUntil(
            [&]
            {
                // The cast needs the plugin's type information to be this process's.
                const auto* shown = dynamic_cast<const TestView*>(content());
                return shown != nullptr && shown->getNumber() == number;
            });
    }

    bool waitForStatus(const std::string& part)
    {
        return waitUntil([&] { return contains(panel.status.getText(), part); });
    }

    bool showsError(const std::string& part) const
    {
        return panel.error.isVisible() && contains(panel.error.getText(), part);
    }

    TemporaryFile cache {};
    EmbeddedCompiler::PluginSettings settings = writeSource();
    ViewDemo::EditableViewDemo view {settings};
    ReloadDemo::ReloadPanel& panel = view.demo.panel.root;
};
} // namespace

// One test, for the source that CMake names is a single file.
auto tViewDemo = test("ViewDemo/savingInTheEditorReplacesTheView") = []
{
    {
        auto demo = OpenDemo {};
        check(demo.content() == nullptr);
        check(contains(demo.panel.status.getText(), "building"));
        check(!demo.panel.error.isVisible());

        check(demo.waitForNumber(1));
        check(demo.view.editor.text() == viewSource);

        demo.saveWith("return 1;", "return 2;");
        check(demo.waitForNumber(2));
        check(TestView::liveCount == 1);
        check(!demo.panel.error.isVisible());

        const auto* working = demo.content();
        demo.saveWith("return 2;", "return missing;");
        check(demo.waitForStatus("Build failed"));
        check(demo.showsError("undeclared identifier 'missing'"));
        check(demo.content() == working);
        check(demo.waitForNumber(2));

        // The error stays until a build succeeds.
        demo.saveWith("return missing;", "return 3;");
        check(demo.waitForStatus("building"));
        check(demo.showsError("undeclared identifier 'missing'"));
        check(demo.content() == working);

        check(demo.waitForNumber(3));
        check(!demo.panel.error.isVisible());
        check(TestView::liveCount == 1);

        demo.saveWith("EACP_RELOADABLE(makeView)", "");
        check(demo.waitForStatus("load failed"));
        check(demo.showsError("EACP_RELOADABLE"));
        check(demo.waitForNumber(3));

        // From here on others write the file.
        Files::writeFile(demo.settings.watchedFiles[0],
                         replaced(viewSource,
                                  "return new PluginView;",
                                  "throw std::runtime_error {\"no view today\"};"));
        check(demo.waitForStatus("made no view"));
        check(demo.showsError("no view today"));
        check(demo.content() == nullptr);
        check(TestView::liveCount == 0);

        Files::writeFile(demo.settings.watchedFiles[0],
                         replaced(viewSource, "return 1;", "return 4;"));
        check(demo.waitForNumber(4));
        check(!demo.panel.error.isVisible());
        check(waitUntil([&]
                        { return contains(demo.view.editor.text(), "return 4;"); }));
    }

    check(TestView::liveCount == 0);
};

auto tLayout = test("ViewDemo/bothSidesFollowTheWindow") = []
{
    auto folder = PluginFolder {};
    auto settings = folder.settings();
    settings.compiler = folder.root.path() / "no compiler";

    auto view = ViewDemo::EditableViewDemo {settings};

    // On macOS only the layout of a window calls resized().
    const auto layOut = [&](float width, float height)
    {
        view.setBounds({0.f, 0.f, width, height});
        view.resized();
        view.demo.resized();
    };

    const auto fits = [&](float width, float height)
    {
        const auto editor = view.editor.getBounds();
        const auto demo = view.demo.getBounds();
        const auto live = view.demo.live.getBounds();

        check(editor.x == 0.f && editor.w > 0.f && editor.h == height);
        check(demo.x == editor.w && demo.h == height);
        check(std::abs(editor.w + demo.w - width) < 0.01f);
        check(live.x > 0.f && live.w > 0.f && live.x + live.w < demo.w);
        check(live.y > 0.f && live.h > 0.f && live.y + live.h < demo.h);
    };

    layOut(1000.f, 500.f);
    fits(1000.f, 500.f);

    // Without a view, the error has all of the room.
    auto& panel = view.demo.panel.root;
    check(waitUntil([&] { return panel.error.isVisible(); }));
    check(view.demo.live.getBounds().h == 0.f);

    panel.errorShare = 0.45f;
    layOut(800.f, 400.f);
    fits(800.f, 400.f);

    panel.showError({});
    layOut(1600.f, 900.f);
    fits(1600.f, 900.f);
};
