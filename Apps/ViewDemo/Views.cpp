#include <eacp/Core/Plugins/ReloadableEntry.h>
#include <eacp/GPU/GPU.h>

// Change a number while View Demo runs, and save. Everything but the last line stays in
// the unnamed namespace, so that the next version shares nothing with this one.

using namespace eacp;
using namespace GPU;

namespace
{
struct QuadVertex
{
    Maths::Vec2 position;
};

constexpr QuadVertex fullQuad[] = {
    {{-1.f, -1.f}},
    {{+1.f, -1.f}},
    {{-1.f, +1.f}},
    {{+1.f, -1.f}},
    {{+1.f, +1.f}},
    {{-1.f, +1.f}},
};

struct RingShader final : ShaderProgram
{
    static constexpr auto rings = 18.f;
    static constexpr auto speed = 3.f;

    RingShader() { compile(); }

    void define() override
    {
        auto position = vertexInput(&QuadVertex::position);
        setPosition(float4(position, 0.f, 1.f));

        auto centred = varying(position);
        auto radius = length(float2(centred.x() * aspect, centred.y()));
        auto wave = sin(radius * rings - time * speed) * 0.5f + 0.5f;

        setFragment(float4(wave * 0.2f, wave * 0.6f, wave, 1.f));
    }

    Uniform<Float> time;
    Uniform<Float> aspect;

    EACP_SHADER(time, aspect)
};

struct RingView final : GPUView
{
    RingView()
    {
        shader.setVertices(fullQuad);
        shader.prepare(sampleCount());
        setContinuous(true);
    }

    void update(Threads::FrameTime frameTime) override
    {
        elapsed += (float) frameTime.delta;
    }

    void render(Frame& frame) override
    {
        const auto size = frame.logicalSize();
        shader.time = elapsed;
        shader.aspect = size.y > 0.f ? size.x / size.y : 1.f;

        auto pass = frame.beginPass({});
        pass.draw(shader);
    }

    RingShader shader;
    float elapsed = 0.f;
};

Graphics::View* makeView()
{
    return new RingView;
}
} // namespace

EACP_RELOADABLE(makeView)
