#pragma once

#include <eacp/Core/Utils/Containers.h>
#include <eacp/Core/Utils/FilePath.h>
#include <eacp/Core/Utils/Pimpl.h>

#include <string>

// Source text whose compilation says "started" and then waits forever, by reading a
// pipe that nothing writes to.
class EndlessSource
{
public:
    // Creates the folder if it is missing.
    explicit EndlessSource(const eacp::FilePath& folder);

    std::string text() const;

    // What the compiler needs besides the text.
    eacp::Vector<std::string> arguments() const;

    // May let a compiler that is still there go on.
    bool isBeingCompiled() const;

private:
    struct Pipe;

    eacp::Pimpl<Pipe> pipe;
};
