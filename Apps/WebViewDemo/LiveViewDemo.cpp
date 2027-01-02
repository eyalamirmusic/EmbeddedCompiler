#include "LiveViewDemo.h"

#include <ResEmbed/ResEmbed.h>

#include <cmath>

namespace WebViewDemo
{
using namespace eacp;
using EmbeddedCompiler::Command;

namespace
{
constexpr auto editorShare = 0.55f;
} // namespace

LiveViewDemo::LiveViewDemo()
{
    source.highlightCpp();
    source.setText(ResEmbed::get("Views.cpp", "ViewDemo").toString());

    live.onBuild = [this] { build(); };

    addSubview(source);
    source.focus();
    build();
}

void LiveViewDemo::build()
{
    live.build({{"View.cpp", source.text()}});
}

void LiveViewDemo::resized()
{
    auto area = getLocalBounds();

    live.toolbar.setBounds(area.removeFromTop(EmbeddedCompiler::Toolbar::height));
    source.setBounds(area.removeFromLeft(std::round(area.w * editorShare)));
    live.setBounds(area);
}

void LiveViewDemo::keyDown(const Graphics::KeyEvent& event)
{
    const auto command = EmbeddedCompiler::getCommand(event);

    if (command != Command::build && command != Command::save)
        passKeyOn();
    else if (!event.isRepeat)
        build();
}

void* LiveViewDemo::nativeFocusTarget()
{
    return source.getHandle();
}
} // namespace WebViewDemo
