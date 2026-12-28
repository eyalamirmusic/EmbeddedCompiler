#include <EmbeddedCompiler/CLibrary/CLibrary.h>

#include <NanoTest/NanoTest.h>

#include <filesystem>

using namespace nano;
using namespace EmbeddedCompiler;

namespace
{
using Arguments = std::vector<std::string>;

CLibrary makeNewLibrary()
{
    return {.libc = "/x/libc.so.6",
            .libm = "/x/libm.so.6",
            .loader = "/x/ld.so",
            .separateParts = {}};
}

// The layout before glibc 2.34.
CLibrary makeOldLibrary()
{
    auto library = makeNewLibrary();
    library.separateParts = {{"pthread", "/x/libpthread.so.0"},
                             {"dl", "/x/libdl.so.2"},
                             {"rt", "/x/librt.so.1"}};

    return library;
}
} // namespace

auto tFind = test("CLibrary/runningLibraryIsFound") = []
{
    auto library = findRunningCLibrary();

    for (const auto& path: {library.libc, library.libm, library.loader})
    {
        check(std::filesystem::path {path}.is_absolute());
        check(std::filesystem::exists(path));
    }

    for (const auto& part: library.separateParts)
        check(std::filesystem::exists(part.path));
};

auto tNew = test("CLibrary/newLibraryHasEveryPart") = []
{
    auto library = makeNewLibrary();

    check(resolveLinkerArgument(library, "-lc")
          == Arguments {"/x/libc.so.6",
                        "-lc_nonshared",
                        "--push-state",
                        "--as-needed",
                        "/x/ld.so",
                        "--pop-state"});
    check(resolveLinkerArgument(library, "-lm") == Arguments {"/x/libm.so.6"});

    for (const auto* part: {"-lpthread", "-ldl", "-lrt"})
        check(resolveLinkerArgument(library, part).empty());
};

auto tOld = test("CLibrary/oldLibraryHasSeparateParts") = []
{
    auto library = makeOldLibrary();

    check(resolveLinkerArgument(library, "-lc")
          == Arguments {"/x/libc.so.6",
                        "-lc_nonshared",
                        "--push-state",
                        "--as-needed",
                        "/x/ld.so",
                        "/x/libpthread.so.0",
                        "--pop-state"});
    check(resolveLinkerArgument(library, "-lpthread")
          == Arguments {"/x/libpthread.so.0"});
    check(resolveLinkerArgument(library, "-ldl") == Arguments {"/x/libdl.so.2"});
    check(resolveLinkerArgument(library, "-lrt") == Arguments {"/x/librt.so.1"});
};

auto tOther = test("CLibrary/otherArgumentsStay") = []
{
    for (const auto* argument: {"-lcrypto", "-lmine", "-lc++", "main.o", "-o"})
        check(resolveLinkerArgument(makeNewLibrary(), argument)
              == Arguments {argument});

    check(resolveLinkerArgument(CLibrary {}, "-lc") == Arguments {"-lc"});
};
