#pragma once

#include "MainView.h"

namespace EmbeddedCompiler
{
// The app's window and, on macOS, its menu bar.
struct MainWindow : eacp::Graphics::ViewWindow<MainView>
{
    explicit MainWindow(const eacp::Graphics::WindowOptions& options = {},
                        const BuildSettings& settings = {});
};
} // namespace EmbeddedCompiler
