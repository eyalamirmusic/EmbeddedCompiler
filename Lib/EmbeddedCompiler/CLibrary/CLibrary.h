#pragma once

#include <string>
#include <vector>

namespace EmbeddedCompiler
{
// A machine's runtime C library, which takes the place of the link-time libc.so
// and libm.so that only development packages have.
struct CLibrary
{
    struct Part
    {
        std::string name;
        std::string path;
    };

    std::string libc;
    std::string libm;
    std::string loader;

    // libpthread, libdl and librt, by the name -l takes. Only before glibc 2.34,
    // which moved what they had into libc.
    std::vector<Part> separateParts;
};

// The one this process runs with. Paths that cannot be found are empty.
CLibrary findRunningCLibrary();

// What a linker needs in place of -lc, -lm, -lpthread, -ldl or -lrt, and the
// argument itself for anything else. -lc also asks for libc_nonshared.a, which has
// to be in the linker's search path.
std::vector<std::string> resolveLinkerArgument(const CLibrary& library,
                                               const std::string& argument);
} // namespace EmbeddedCompiler
