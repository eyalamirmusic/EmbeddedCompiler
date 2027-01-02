#pragma once

#include <clang/Frontend/Utils.h>
#include <clang/Serialization/ModuleFileExtension.h>

#include <memory>

namespace EmbeddedCompiler::Toolchain
{
// Adds to a precompiled header what clang leaves out of it and code depends on. Under
// the Microsoft ABI those are
// - the copy constructors of thrown classes. Without them, catching by value copies
//   the bytes.
// - the variables and typedefs that types without a name are called after in symbols.
// Needed both where the file is written and where it is used.
class PrecompiledState final
    : public llvm::RTTIExtends<PrecompiledState, clang::ModuleFileExtension>
{
public:
    static char ID;

    clang::ModuleFileExtensionMetadata getExtensionMetadata() const override;

    std::unique_ptr<clang::ModuleFileExtensionWriter>
        createExtensionWriter(clang::ASTWriter& writer) override;

    std::unique_ptr<clang::ModuleFileExtensionReader>
        createExtensionReader(const clang::ModuleFileExtensionMetadata& metadata,
                              clang::ASTReader& reader,
                              clang::serialization::ModuleFile& file,
                              const llvm::BitstreamCursor& stream) override;

    // Whether the file that was written has all of it. Not if the headers leave a
    // #pragma in effect that would be lost, like data_seg or vtordisp.
    bool isComplete() const { return isWritten; }

    // A compilation that uses the file needs this as well.
    std::shared_ptr<clang::DependencyCollector> makeStarter();

private:
    class Writer;
    class Reader;
    class Starter;

    bool isWritten = false;
    Reader* reader = nullptr;
};
} // namespace EmbeddedCompiler::Toolchain
