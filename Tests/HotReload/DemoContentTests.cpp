#include "PluginFolder.h"

#include <PluginDemo/DemoContent.h>

#include <eacp/Core/App/App.h>

using namespace nano;
using namespace eacp;

namespace
{
const auto needsNoDisplayOrHardwareGPU = []
{
    Apps::setHeadless(true);
    setEnv("EACP_VK_SOFTWARE", "1");
    return true;
}();

bool waitForMessage(const PluginDemo::DemoContent& content, const std::string& text)
{
    return waitUntil(
        [&]
        { return content.message.getText() == text && !content.error.isVisible(); });
}

bool waitForError(const PluginDemo::DemoContent& content, const std::string& part)
{
    return waitUntil(
        [&]
        {
            return content.error.isVisible()
                   && contains(content.error.getText(), part);
        });
}
} // namespace

auto tDemo = test("PluginDemo/keepsTheLastTextWhileThePluginIsBroken") = []
{
    auto folder = PluginFolder {};
    folder.writeMessage("\"A\"");

    auto view = PluginDemo::DemoView {UI::HostOptions {}, folder.settings()};
    const auto& content = view.root;

    check(contains(content.source.getText(), folder.source.str()));
    check(content.message.getText().empty());
    check(!content.error.isVisible());
    check(waitForMessage(content, "A"));

    folder.writeMessage("missing");
    check(waitForError(content, "undeclared identifier"));
    check(content.status.getText() == "Build failed");
    check(content.message.getText() == "A");

    folder.writeFunction("throw std::runtime_error {\"no luck\"};");
    check(waitForError(content, "getMessage: no luck"));
    check(content.message.getText() == "A");

    folder.writeMessage("\"B\"");
    check(waitForMessage(content, "B"));
};
