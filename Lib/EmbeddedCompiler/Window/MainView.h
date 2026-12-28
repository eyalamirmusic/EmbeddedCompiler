#pragma once

#include "CodePane.h"
#include "LogLimiter.h"
#include "Toolbar.h"

#include <EmbeddedCompiler/Build/Builder.h>

namespace EmbeddedCompiler
{
// The content of the window. Destroying it ends a build that is still running.
// There is no way to open or save a file.
class MainView : public eacp::Graphics::View
{
public:
    explicit MainView(const BuildSettings& settings = {});

    // Does nothing while a build is running.
    void build();
    void cancel();

    [[nodiscard]] bool isBuilding() const;

    void resized() override;
    void keyDown(const eacp::Graphics::KeyEvent& event) override;
    void* nativeFocusTarget() override;

    Toolbar toolbar;
    CodePane source;
    CodePane log;

private:
    void finish(const BuildResult& result);
    void showBuiltFile(const eacp::FilePath& file);

    LogLimiter logLimiter;
    Builder builder;
};
} // namespace EmbeddedCompiler
