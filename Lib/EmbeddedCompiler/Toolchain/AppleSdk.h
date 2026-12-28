#pragma once

#include <optional>
#include <string>

namespace EmbeddedCompiler::Toolchain
{
// Whether clang takes its SDK from SDKROOT.
bool isSdkRootUsable();

// The macOS SDK of the selected developer directory, or else of an installed one.
std::optional<std::string> findMacOSSdk();
} // namespace EmbeddedCompiler::Toolchain
