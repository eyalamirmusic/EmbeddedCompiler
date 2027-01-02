#include "PluginFolder.h"

#include "Test View/TestView.h"

#include <EmbeddedCompiler/HotReload/PluginTarget.h>
#include <EmbeddedCompiler/HotReload/ReloadableView.h>

#include <mach-o/dyld.h>

using namespace nano;
using namespace eacp;
using namespace EmbeddedCompiler;

namespace
{
constexpr auto viewSource = R"(
#include "TestView.h"
#include <eacp/Core/Plugins/ReloadableEntry.h>

using namespace eacp;
using namespace GPU;

namespace
{
struct QuadVertex
{
    Maths::Vec2 position;
};

constexpr QuadVertex fullQuad[] = {
    {{-1.f, -1.f}}, {{+1.f, -1.f}}, {{-1.f, +1.f}},
    {{+1.f, -1.f}}, {{+1.f, +1.f}}, {{-1.f, +1.f}},
};

struct ColourShader final : ShaderProgram
{
    ColourShader() { compile(); }

    void define() override
    {
        auto position = vertexInput(&QuadVertex::position);
        setPosition(float4(position, 0.f, 1.f));

        // x() is constrained, which Apple's compiler and clang name differently.
        auto across = varying(position).x();
        setFragment(float4(red, green, across * 0.f, 1.f));
    }

    Uniform<Float> red;
    Uniform<Float> green;

    EACP_SHADER(red, green)
};

struct PluginView final : TestView
{
    PluginView()
    {
        shader.setVertices(fullQuad);
        shader.prepare(sampleCount());
    }

    int getNumber() const override { return NUMBER; }
    const Device* getDevice() const override { return &Device::shared(); }

    void render(Frame& frame) override
    {
        shader.red = RED;
        shader.green = GREEN;

        auto pass = frame.beginPass({});
        pass.draw(shader);
    }

    ColourShader shader;
};

Graphics::View* makeView()
{
    FACTORY
}
} // namespace

EACP_RELOADABLE(makeView)
)";

void writeView(int number,
               const std::string& colour,
               const std::string& factory = "return new PluginView;")
{
    const auto text = "#define NUMBER " + std::to_string(number) + "\n#define RED "
                      + (colour == "red" ? "1.f" : "0.f") + "\n#define GREEN "
                      + (colour == "green" ? "1.f" : "0.f") + "\n#define FACTORY "
                      + factory + "\n" + viewSource;

    Files::writeFile(getPluginSettings().watchedFiles[0], text);
}

// The cast needs the plugin's type information to be this process's.
TestView* getTestView(ReloadableView& view)
{
    return dynamic_cast<TestView*>(view.getContent());
}

bool waitForNumber(ReloadableView& view, int number)
{
    const auto showsNumber = [&]
    {
        const auto* content = getTestView(view);
        return content != nullptr && content->getNumber() == number;
    };

    const auto shown = waitUntil(showsNumber);

    if (!shown)
        LOG(view.getPlugin().describeState() + "\n" + view.getError());

    return shown;
}

bool waitForState(ReloadableView& view, ReloadablePlugin::State state)
{
    return ::waitForState(view.getPlugin(), state);
}

void checkColour(ReloadableView& view, const Graphics::Color& expected)
{
    if (!GPU::Device::shared().isValid())
    {
        LOG("No GPU: the rendered colour is not checked");
        return;
    }

    const auto image = view.getContent()->renderToImage(1.f);
    check(image.isValid());

    const auto colour = image.at(image.width() / 2, image.height() / 2);
    check(std::abs(colour.r - expected.r) < 0.02f);
    check(std::abs(colour.g - expected.g) < 0.02f);
    check(std::abs(colour.b - expected.b) < 0.02f);
}

int countLoadedPlugins()
{
    auto count = 0;

    for (auto index = 0u; index < _dyld_image_count(); ++index)
        if (std::string_view {_dyld_get_image_name(index)}.ends_with("/Plugin.so"))
            ++count;

    return count;
}
} // namespace

// One test, for the source that CMake names is a single file.
auto tViewPlugin = test("ViewPlugin/sharesTheHostsEacp") = []
{
    const auto red = Graphics::Color {1.f, 0.f, 0.f};
    const auto green = Graphics::Color {0.f, 1.f, 0.f};

    const auto cache = TemporaryFile {};
    auto settings = getPluginSettings();
    settings.cacheDirectory = cache.path();

    writeView(1, "red");

    {
        auto view = ReloadableView {settings};
        view.setBounds({0.f, 0.f, 32.f, 16.f});

        // On macOS only the layout of a window calls it.
        view.resized();
        check(view.getContent() == nullptr);

        check(waitForNumber(view, 1));
        check(TestView::liveCount == 1);
        check(getTestView(view)->getDevice() == &GPU::Device::shared());
        check(getTestView(view)->getLocalBounds().w == 32.f);
        checkColour(view, red);

        writeView(2, "green");
        check(waitForNumber(view, 2));
        check(view.getPlugin().getGeneration() == 2);
        check(TestView::liveCount == 1);
        checkColour(view, green);
        check(waitUntil([] { return countLoadedPlugins() == 1; }));

        const auto* working = view.getContent();
        writeView(3, "red", "return new MissingView;");
        check(waitForState(view, ReloadablePlugin::State::BuildFailed));
        check(contains(view.getError(), "error: unknown type name 'MissingView'"));
        check(view.getContent() == working);
        check(getTestView(view)->getNumber() == 2);
        checkColour(view, green);

        // Compiles, but lists no factory of views.
        Files::writeFile(getPluginSettings().watchedFiles[0],
                         "#include <eacp/Core/Plugins/ReloadableEntry.h>\n"
                         "static int getOne() { return 1; }\n"
                         "EACP_RELOADABLE(getOne)\n");
        check(waitForState(view, ReloadablePlugin::State::LoadFailed));
        check(contains(view.getError(), "EACP_RELOADABLE"));
        check(view.getContent() == working);
        check(getTestView(view)->getNumber() == 2);

        writeView(4, "red", "throw std::runtime_error {\"no view today\"};");
        check(waitUntil([&] { return view.getPlugin().getGeneration() == 3; }));
        check(view.getContent() == nullptr);
        check(contains(view.getError(), "no view today"));
        check(TestView::liveCount == 0);

        writeView(5, "red");
        check(waitForNumber(view, 5));
        check(view.getError().empty());
        checkColour(view, red);
    }

    check(TestView::liveCount == 0);
};
