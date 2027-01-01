#include "EditableDemo.h"

namespace PluginDemo
{
using namespace eacp;

EditableDemo::EditableDemo(const EmbeddedCompiler::PluginSettings& settings)
    : EditableSource(settings)
    , demo(UI::HostOptions {}, settings)
{
    setDemo(demo, demo.root);
}
} // namespace PluginDemo
