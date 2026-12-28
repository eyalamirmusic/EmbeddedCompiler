#include "Workspace.h"

#include <NanoTest/NanoTest.h>

using namespace nano;
using namespace eacp;

namespace
{
struct ExpectedText
{
    const char* file;
    const char* part;
};

constexpr ExpectedText expectedTexts[] = {
    {"README.md", "snapshot.debian.org"},
    {"EmbeddedCompiler/LICENSE", "MIT License"},
    {"LLVM/llvm/LICENSE.TXT", "LLVM Exceptions to the Apache 2.0 License"},
    {"LLVM/clang/LICENSE.TXT", "LLVM Exceptions to the Apache 2.0 License"},
    {"LLVM/lld/LICENSE.TXT", "LLVM Exceptions to the Apache 2.0 License"},
    {"LLVM/libcxx/LICENSE.TXT", "LLVM Exceptions to the Apache 2.0 License"},
    {"LLVM/libcxxabi/LICENSE.TXT", "LLVM Exceptions to the Apache 2.0 License"},
    {"LLVM/libunwind/LICENSE.TXT", "LLVM Exceptions to the Apache 2.0 License"},
    {"LLVM/compiler-rt/LICENSE.TXT", "LLVM Exceptions to the Apache 2.0 License"},
#ifdef __linux__
    {"glibc/COPYING.LIB", "GNU LESSER GENERAL PUBLIC LICENSE"},
    {"glibc/LICENSES", "GNU C Library"},
    {"glibc/debian-copyright", "GNU C Library"},
    {"linux/LICENSES/preferred/GPL-2.0", "GNU GENERAL PUBLIC LICENSE"},
    {"linux/LICENSES/exceptions/Linux-syscall-note", "user programs"},
    {"linux/debian-copyright", "Linux"},
#endif
    {"tree-sitter/LICENSE", "MIT"},
    {"tree-sitter-c/LICENSE", "MIT"},
    {"tree-sitter-cpp/LICENSE", "MIT"},
    {"eacp/LICENSE", "MIT License"},
    {"ECode/LICENSE", "MIT License"},
    {"glslang/LICENSE.txt", "The Khronos Group"}};
} // namespace

auto tLicenses = test("Licenses/areStagedInTheDataFolder") = []
{
    auto folder = getDataFolder() / "licenses";

    for (const auto& [file, part]: expectedTexts)
    {
        auto path = FilePath {(folder / file).string()};

        check(Files::isFile(path));
        check(Files::isFile(path) && contains(Files::readFile(path), part));
    }
};
