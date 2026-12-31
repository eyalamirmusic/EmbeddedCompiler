#pragma once

#include "CodePane.h"
#include "LogLimiter.h"
#include "Toolbar.h"

#include <EmbeddedCompiler/Build/Builder.h>
#include <EmbeddedCompiler/Build/ProgramRunner.h>

namespace EmbeddedCompiler
{
// The content of the window. Where canRunPrograms(), a build ends with running what it
// built. Destroying the view ends a build that is still running. There is no way to open
// or save a file.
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
    void runProgram(const eacp::FilePath& file);
    void finishProgram(const ProgramResult& result);

    void showOutput(std::string_view text);

    // On a line of its own.
    void showNote(std::string_view text);

    LogLimiter logLimiter;
    Builder builder;
    ProgramRunner program;
};
} // namespace EmbeddedCompiler
