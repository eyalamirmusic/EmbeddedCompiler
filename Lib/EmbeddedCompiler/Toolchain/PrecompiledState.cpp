#include "PrecompiledState.h"

#include <clang/AST/ASTContext.h>
#include <clang/AST/Decl.h>
#include <clang/AST/DeclCXX.h>
#include <clang/AST/DynamicRecursiveASTVisitor.h>
#include <clang/Basic/TargetInfo.h>
#include <clang/Lex/HeaderSearch.h>
#include <clang/Lex/PPCallbacks.h>
#include <clang/Lex/Preprocessor.h>
#include <clang/Sema/Sema.h>
#include <clang/Serialization/ASTBitCodes.h>
#include <clang/Serialization/ASTDeserializationListener.h>
#include <clang/Serialization/ASTReader.h>
#include <clang/Serialization/ASTWriter.h>
#include <llvm/ADT/DenseMap.h>
#include <llvm/ADT/DenseSet.h>
#include <llvm/ADT/SmallVector.h>
#include <llvm/Bitstream/BitstreamReader.h>
#include <llvm/Bitstream/BitstreamWriter.h>
#include <llvm/Support/Error.h>

#include <cstdint>
#include <utility>

namespace EmbeddedCompiler::Toolchain
{
namespace
{
constexpr auto blockName = "embedded-compiler.state";
constexpr auto pairsRecord =
    static_cast<unsigned>(clang::serialization::FIRST_EXTENSION_RECORD_ID);

// Each type and the declaration that belongs to it, one after the other.
using Pairs = llvm::SmallVector<std::uint64_t, 0>;

template <typename Stack>
bool isInEffect(const Stack& stack)
{
    return stack.hasValue() || !stack.Stack.empty();
}

// Whether a #pragma of the headers applies to what follows them, and is one that a
// precompiled header does not keep.
bool hasLostPragmas(const clang::Sema& sema)
{
    return isInEffect(sema.VtorDispStack) || isInEffect(sema.DataSegStack)
           || isInEffect(sema.BSSSegStack) || isInEffect(sema.ConstSegStack)
           || isInEffect(sema.CodeSegStack)
           || isInEffect(sema.StrictGuardStackCheckStack)
           || sema.CurInitSeg != nullptr || sema.VisContext != nullptr
           || !sema.FunctionToSectionMap.empty()
           || !sema.PragmaAttributeStack.empty()
           || !sema.MSFunctionNoBuiltins.empty() || !sema.MSPragmaOptimizeIsOn
           || !sema.Context.SectionInfos.empty()
           || sema.PP.getHeaderSearchInfo().HasIncludeAliasMap();
}

class PairCollector final : public clang::DynamicRecursiveASTVisitor
{
public:
    PairCollector(clang::ASTContext& contextToUse, clang::ASTWriter& writerToUse)
        : context(contextToUse)
        , writer(writerToUse)
    {
        ShouldVisitTemplateInstantiations = true;
        ShouldVisitImplicitCode = true;
        ShouldWalkTypesOfTypeLocs = false;
    }

    bool VisitTagDecl(clang::TagDecl* declaration) override
    {
        auto* tag = declaration->getCanonicalDecl();

        if (!seen.insert(tag).second)
            return true;

        if (auto* record = llvm::dyn_cast<clang::CXXRecordDecl>(tag))
            add(tag, context.getCopyConstructorForExceptionObject(record));

        add(tag, context.getDeclaratorForUnnamedTagDecl(tag));
        add(tag, context.getTypedefNameForUnnamedTagDecl(tag));

        return true;
    }

    const Pairs& getPairs() const { return pairs; }
    bool hasAll() const { return isComplete; }

private:
    void add(const clang::TagDecl* tag, const clang::Decl* other)
    {
        if (other == nullptr || !writer.wasDeclEmitted(tag))
            return;

        other = other->getCanonicalDecl();

        if (!writer.wasDeclEmitted(other))
        {
            isComplete = false;
            return;
        }

        pairs.push_back(writer.getDeclID(tag).getRawValue());
        pairs.push_back(writer.getDeclID(other).getRawValue());
    }

    clang::ASTContext& context;
    clang::ASTWriter& writer;
    llvm::DenseSet<const clang::TagDecl*> seen;
    Pairs pairs;
    bool isComplete = true;
};

Pairs readPairs(llvm::BitstreamCursor stream)
{
    auto pairs = Pairs {};

    while (true)
    {
        auto entry = stream.advanceSkippingSubblocks();

        if (!entry)
        {
            llvm::consumeError(entry.takeError());
            return pairs;
        }

        if (entry->Kind != llvm::BitstreamEntry::Record)
            return pairs;

        auto record = Pairs {};
        auto code = stream.readRecord(entry->ID, record);

        if (!code)
        {
            llvm::consumeError(code.takeError());
            return pairs;
        }

        if (*code == pairsRecord)
            pairs = std::move(record);
    }
}
} // namespace

char PrecompiledState::ID = 0;

class PrecompiledState::Writer final : public clang::ModuleFileExtensionWriter
{
public:
    Writer(PrecompiledState& stateToUse, clang::ASTWriter& writerToUse)
        : ModuleFileExtensionWriter(&stateToUse)
        , state(stateToUse)
        , writer(writerToUse)
    {
    }

    void writeExtensionContents(clang::Sema& sema,
                                llvm::BitstreamWriter& stream) override
    {
        state.isWritten = !hasLostPragmas(sema);

        auto& context = sema.Context;

        if (!state.isWritten || !context.getTargetInfo().getCXXABI().isMicrosoft())
            return;

        auto collector = PairCollector {context, writer};
        collector.TraverseAST(context);
        state.isWritten = collector.hasAll();
        stream.EmitRecord(pairsRecord, collector.getPairs());
    }

private:
    PrecompiledState& state;
    clang::ASTWriter& writer;
};

// Most of the types are never read from the file, so that each gets what belongs to it
// when it is.
class PrecompiledState::Reader final
    : public clang::ModuleFileExtensionReader
    , public clang::ASTDeserializationListener
{
public:
    Reader(PrecompiledState& state,
           clang::ASTReader& readerToUse,
           clang::serialization::ModuleFile& file,
           const llvm::BitstreamCursor& stream)
        : ModuleFileExtensionReader(&state)
        , reader(readerToUse)
    {
        const auto pairs = readPairs(stream);
        auto getId = [&](std::uint64_t id)
        {
            return reader.getGlobalDeclID(file,
                                          clang::LocalDeclID::get(reader, file, id));
        };

        for (auto index = std::size_t {0}; index + 1 < pairs.size(); index += 2)
            others[getId(pairs[index])].push_back(getId(pairs[index + 1]));

        state.reader = this;
    }

    void start()
    {
        if (others.empty())
            return;

        reader.setDeserializationListener(this);

        for (const auto& [id, belonging]: others)
            if (const auto* read = reader.GetExistingDecl(id))
                DeclRead(id, read);
    }

    void DeclRead(clang::GlobalDeclID id, const clang::Decl* declaration) override
    {
        const auto found = others.find(id);

        if (found == others.end() || declaration == nullptr)
            return;

        // The context's functions take it without const.
        auto* tag = llvm::cast<clang::TagDecl>(reader.GetDecl(id));

        for (const auto other: found->second)
            if (auto* read = reader.GetDecl(other))
                restore(tag, read);
    }

private:
    void restore(clang::TagDecl* tag, clang::Decl* other)
    {
        auto& context = reader.getContext();

        // A constructor is a declarator too.
        if (auto* constructor = llvm::dyn_cast<clang::CXXConstructorDecl>(other))
            context.addCopyConstructorForExceptionObject(
                llvm::cast<clang::CXXRecordDecl>(tag), constructor);
        else if (auto* name = llvm::dyn_cast<clang::TypedefNameDecl>(other))
            context.addTypedefNameForUnnamedTagDecl(tag, name);
        else
            context.addDeclaratorForUnnamedTagDecl(
                tag, llvm::cast<clang::DeclaratorDecl>(other));
    }

    clang::ASTReader& reader;
    llvm::DenseMap<clang::GlobalDeclID, llvm::SmallVector<clang::GlobalDeclID, 1>>
        others;
};

// Clang removes the listener after it has opened the file, if the language has modules
// as C++20 does. It enters the source after that, and before it generates any code.
class PrecompiledState::Starter final : public clang::DependencyCollector
{
public:
    explicit Starter(PrecompiledState& stateToUse)
        : state(stateToUse)
    {
    }

    void attachToPreprocessor(clang::Preprocessor& preprocessor) override
    {
        preprocessor.addPPCallbacks(std::make_unique<Callbacks>(state));
    }

    void attachToASTReader(clang::ASTReader&) override {}

private:
    class Callbacks final : public clang::PPCallbacks
    {
    public:
        explicit Callbacks(PrecompiledState& stateToUse)
            : state(stateToUse)
        {
        }

        void FileChanged(clang::SourceLocation,
                         FileChangeReason,
                         clang::SrcMgr::CharacteristicKind,
                         clang::FileID) override
        {
            if (auto* reader = std::exchange(state.reader, nullptr))
                reader->start();
        }

    private:
        PrecompiledState& state;
    };

    PrecompiledState& state;
};

std::shared_ptr<clang::DependencyCollector> PrecompiledState::makeStarter()
{
    return std::make_shared<Starter>(*this);
}

clang::ModuleFileExtensionMetadata PrecompiledState::getExtensionMetadata() const
{
    return {blockName, 1, 0, ""};
}

std::unique_ptr<clang::ModuleFileExtensionWriter>
    PrecompiledState::createExtensionWriter(clang::ASTWriter& writer)
{
    return std::make_unique<Writer>(*this, writer);
}

std::unique_ptr<clang::ModuleFileExtensionReader>
    PrecompiledState::createExtensionReader(
        const clang::ModuleFileExtensionMetadata&,
        clang::ASTReader& reader,
        clang::serialization::ModuleFile& file,
        const llvm::BitstreamCursor& stream)
{
    return std::make_unique<Reader>(*this, reader, file, stream);
}
} // namespace EmbeddedCompiler::Toolchain
