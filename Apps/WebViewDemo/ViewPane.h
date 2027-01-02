#pragma once

#include <eacp/Graphics/Graphics.h>

#include <functional>
#include <map>
#include <string>

namespace WebViewDemo
{
// The text for each path, as LiveView.js takes them.
using SourceFiles = std::map<std::string, std::string>;

// What LiveView.js reports. Its constructor describes each type.
struct ViewState
{
    std::string type;
    std::string text;

    // In bytes, while downloading.
    double loaded = 0.0;
    double total = 0.0;
};

// A place in the page, in front of the window, for a View that the browser compiles. It is
// not a view itself: the owner gives it bounds in the window. There can be only one.
class ViewPane
{
public:
    ViewPane();
    ~ViewPane();

    ViewPane(const ViewPane&) = delete;
    ViewPane& operator=(const ViewPane&) = delete;

    // Ends a build that is running, which then reports nothing more.
    void show(const SourceFiles& files);
    void cancel();

    void setBounds(const eacp::Graphics::Rect& bounds);

    // Never called from within the functions above.
    std::function<void(const ViewState&)> onState = [](const auto&) {};

    // The keys for saving were pressed while the window did not have the keyboard.
    std::function<void()> onSave = [] {};
};
} // namespace WebViewDemo
