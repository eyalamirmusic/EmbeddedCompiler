#pragma once

#include <string>
#include <vector>

namespace EmbeddedCompiler::Toolchain
{
enum class Language
{
    c,
    cxx
};

// The app's subcommand that must lead to runClang() for this language: clang
// may start the app again through it.
std::string getClangCommandName(Language language);

// Takes the clang command's own arguments and uses the process's standard
// streams. Links with the embedded lld. Returns the exit code, except that a
// fatal error in lld ends the process. Call at most once per process.
int runClang(Language language, const std::vector<std::string>& arguments);

// The app's subcommand that must lead to runLinker(): clang prints link commands
// with it.
std::string getLinkerCommandName();

// The lld command whose arguments runLinker() takes: ld.lld, ld64.lld, lld-link or
// wasm-ld.
std::string getLldCommandName();

// The same contract as runClang(), for lld's arguments.
int runLinker(const std::vector<std::string>& arguments);

// One line, as the embedded tool itself reports it.
std::string getClangVersion();
std::string getLldVersion();
} // namespace EmbeddedCompiler::Toolchain
