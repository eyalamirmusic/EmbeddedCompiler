#pragma once

#include "CompileCache.h"

#include <clang/Frontend/CompilerInvocation.h>
#include <clang/Frontend/Utils.h>
#include <llvm/ADT/ArrayRef.h>
#include <llvm/ADT/STLFunctionalExtras.h>
#include <llvm/ADT/StringRef.h>
#include <llvm/Option/Arg.h>
#include <llvm/Support/BuryPointer.h>
#include <llvm/Support/Chrono.h>

#include <memory>
#include <optional>
#include <string>
#include <utility>

namespace EmbeddedCompiler::Toolchain
{
// A cc1 job whose results can be cached.
struct CompileJob
{
    llvm::ArrayRef<const char*> arguments;
    clang::CompilerInvocation invocation;
    // As in the arguments.
    std::string source;
};

// Nothing if the job does not compile one C or C++ source to an object file, or if it
// reads or writes more than that and the headers.
std::optional<CompileJob> parseCompileJob(llvm::ArrayRef<const char*> arguments);

using ArgumentPredicate = llvm::function_ref<bool(const llvm::opt::Arg&)>;

// Adds the arguments of the job, except for those that the result does not depend on,
// and what they depend on themselves. The folder of the source is for a job that leaves
// the source out, and only counts for a result that is not portable.
std::optional<CacheKeys> makeKeys(const CompileJob& job,
                                  const CacheKey& start,
                                  ArgumentPredicate isLeftOut,
                                  llvm::StringRef sourceFolder = {});

// An assembler statement can read files without telling clang.
bool mayReadFilesInAssembler(llvm::StringRef text);

// Collects what a compilation reads, apart from its source and the contents of a
// precompiled header.
class InputRecorder final : public clang::DependencyCollector
{
public:
    explicit InputRecorder(const CompileJob& job);

    // Nothing if a file has changed since the time given. The base class has another
    // Dependencies.
    std::optional<Toolchain::Dependencies>
        examine(llvm::sys::TimePoint<> since) const;

    // Whether the result can change while all of these files stay the same.
    bool isVolatile() const;

    // Whether __BASE_FILE__ was used.
    bool usesSourceName() const { return hasSourceName; }

    // Whether every working folder gives the same.
    bool isPortable() const;

    void attachToPreprocessor(clang::Preprocessor& preprocessor) override;
    void attachToASTReader(clang::ASTReader&) override {}
    bool needSystemDependencies() override { return true; }
    bool sawDependency(
        llvm::StringRef name, bool, bool, bool, bool, bool isMissing) override;

private:
    class Watcher;

    std::string source;
    std::vector<std::string> extraFiles;
    std::vector<std::string> absentFiles;
    unsigned timesEntered = 0;
    bool looksBesideIncluders = false;
    bool dependsOnTime = false;
    bool hasUnknownInputs = false;
    bool hasSourceName = false;
    bool dependsOnFolder = false;
};

struct CompileResult
{
    int exitCode = 0;
    bool hasMessages = false;
    // Nothing in this process can be trusted then.
    bool hasCrashed = false;

    std::shared_ptr<InputRecorder> inputs;
    // Of the precompiled header that was used.
    Dependencies precompiledInputs;
    bool isPrecompiledPortable = true;
};

// As clang does, leaves the memory of a finished job to the end of the process.
template <typename T>
void release(std::unique_ptr<T> object, const CompileJob& job)
{
    if (job.invocation.getFrontendOpts().DisableFree)
        llvm::BuryPointer(std::move(object));
}
} // namespace EmbeddedCompiler::Toolchain
