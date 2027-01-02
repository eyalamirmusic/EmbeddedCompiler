#include "Shared/Palette.h"

#include <eacp/Core/Plugins/ReloadableEntry.h>
#include <eacp/GPU/GPU.h>

// Change a number in any file of this folder while Directory Demo runs, and save. Only
// one of the files has EACP_RELOADABLE.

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

struct FlowerShader final : ShaderProgram
{
    FlowerShader() { compile(); }

    void define() override
    {
        auto position = vertexInput(&QuadVertex::position);
        setPosition(float4(position, 0.f, 1.f));

        auto centred = varying(position);
        auto x = centred.x() * aspect;
        auto y = centred.y();
        auto radius = length(float2(x, y));
        auto edge = sin(atan2(y, x) * Sample::petals + time) * 0.2f + 0.6f;
        auto light = 1.f - smoothstep(edge - 0.3f, edge, radius);

        setFragment(float4(colour * light, 1.f));
    }

    Uniform<Float3> colour;
    Uniform<Float> time;
    Uniform<Float> aspect;

    EACP_SHADER(colour, time, aspect)
};

struct FlowerView final : GPUView
{
    FlowerView()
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
        shader.colour = Sample::getColour(elapsed);
        shader.time = elapsed;
        shader.aspect = size.y > 0.f ? size.x / size.y : 1.f;

        auto pass = frame.beginPass({});
        pass.draw(shader);
    }

    FlowerShader shader;
    float elapsed = 0.f;
};

Graphics::View* makeView()
{
    return new FlowerView;
}
} // namespace

EACP_RELOADABLE(makeView)
