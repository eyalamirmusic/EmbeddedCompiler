#include "Cc1.h"

#include <llvm/ADT/ArrayRef.h>
#include <llvm/ADT/StringRef.h>
#include <llvm/Support/Allocator.h>
#include <llvm/Support/CommandLine.h>
#include <llvm/Support/Error.h>
#include <llvm/Support/raw_ostream.h>

#include <utility>

// Defined in the embedded-clang-tools target.
int cc1_main(llvm::ArrayRef<const char*> arguments,
             const char* executable,
             void* addressInExecutable);
int cc1as_main(llvm::ArrayRef<const char*> arguments,
               const char* executable,
               void* addressInExecutable);

namespace EmbeddedCompiler::Toolchain
{
int runCc1(llvm::SmallVectorImpl<const char*>& arguments)
{
    llvm::cl::ResetAllOptionOccurrences();

    auto allocator = llvm::BumpPtrAllocator {};
    auto expansion =
        llvm::cl::ExpansionContext {allocator, llvm::cl::TokenizeGNUCommandLine};

    if (auto error = expansion.expandResponseFiles(arguments))
    {
        llvm::errs() << llvm::toString(std::move(error)) << '\n';
        return 1;
    }

    const auto* executable = arguments[0];
    const auto tool = llvm::StringRef {arguments[1]};
    const auto all = llvm::ArrayRef<const char*> {arguments};
    auto* addressInExecutable = reinterpret_cast<void*>(&runCc1);

    if (tool == "-cc1")
        return cc1_main(all.drop_front(1), executable, addressInExecutable);

    if (tool == "-cc1as")
        return cc1as_main(all.drop_front(2), executable, addressInExecutable);

    llvm::errs() << "error: unknown integrated tool '" << tool << "'\n";
    return 1;
}
} // namespace EmbeddedCompiler::Toolchain
