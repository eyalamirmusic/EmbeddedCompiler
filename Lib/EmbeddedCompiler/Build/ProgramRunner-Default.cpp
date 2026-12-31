#include "ProgramRunner.h"

namespace EmbeddedCompiler
{
struct ProgramRunner::Run
{
};

ProgramRunner::ProgramRunner() = default;
ProgramRunner::~ProgramRunner() = default;

bool canRunPrograms()
{
    return false;
}

void ProgramRunner::run(const eacp::FilePath&) {}

void ProgramRunner::stop() {}

bool ProgramRunner::isRunning() const
{
    return false;
}
} // namespace EmbeddedCompiler
