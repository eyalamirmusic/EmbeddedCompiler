#include "Dsymutil.h"

#include <llvm/ADT/SmallVector.h>
#include <llvm/Support/LLVMDriver.h>

// Defined in the embedded-dsymutil target.
int dsymutil_main(int argc, char** argv, const llvm::ToolContext& context);

namespace EmbeddedCompiler::Toolchain
{
int runDsymutil(llvm::ArrayRef<const char*> arguments)
{
    constexpr auto* name = "dsymutil";

    // A reproducer would copy the user's files to a temporary folder after a crash.
    auto all = llvm::SmallVector<const char*, 8> {name, "--reproducer=Off"};
    all.append(arguments.begin(), arguments.end());

    return dsymutil_main(static_cast<int>(all.size()),
                         const_cast<char**>(all.data()),
                         {name, nullptr, false});
}
} // namespace EmbeddedCompiler::Toolchain
