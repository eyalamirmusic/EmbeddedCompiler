#include "PrecompiledIncludes.h"

#include "PrecompiledState.h"

#include <clang/Basic/Diagnostic.h>
#include <clang/Basic/DiagnosticFrontend.h>
#include <clang/Basic/SourceManager.h>
#include <clang/Frontend/CompilerInstance.h>
#include <clang/Frontend/CompilerInvocation.h>
#include <clang/Frontend/FrontendAction.h>
#include <clang/Frontend/TextDiagnosticPrinter.h>
#include <clang/FrontendTool/Utils.h>
#include <clang/Lex/Lexer.h>
#include <clang/Lex/Preprocessor.h>
#include <clang/Lex/PreprocessorOptions.h>
#include <clang/Options/Options.h>
#include <clang/Serialization/ASTWriter.h>
#include <llvm/ADT/STLFunctionalExtras.h>
#include <llvm/ADT/SmallString.h>
#include <llvm/ADT/StringExtras.h>
#include <llvm/Support/CrashRecoveryContext.h>
#include <llvm/Support/ErrorHandling.h>
#include <llvm/Support/FileSystem.h>
#include <llvm/Support/MemoryBuffer.h>
#include <llvm/Support/Path.h>
#include <llvm/Support/Process.h>
#include <llvm/Support/Signals.h>
#include <llvm/Support/VirtualFileSystem.h>
#include <llvm/Support/raw_ostream.h>

#include <chrono>
#include <memory>
#include <string>
#include <utility>

namespace EmbeddedCompiler::Toolchain
{
namespace
{
struct LeadingIncludes
{
    // A line for each, without what is between them.
    std::string text;
    // How much of the source they take up.
    unsigned size = 0;
    bool hasQuoted = false;
};

// Finds the #includes that a source starts with. What follows anything else than
// comments and empty lines is left out, since it can depend on that: a #define for one.
LeadingIncludes findLeadingIncludes(llvm::StringRef source,
                                    const clang::LangOptions& language)
{
    auto lexer = clang::Lexer {clang::SourceLocation {},
                               language,
                               source.begin(),
                               source.begin(),
                               source.end()};
    lexer.SetCommentRetentionState(true);

    auto token = clang::Token {};
    auto next = [&] { lexer.LexFromRawLexer(token); };
    auto getOffset = [&]
    { return lexer.getCurrentBufferOffset() - token.getLength(); };

    auto includes = LeadingIncludes {};
    next();

    while (true)
    {
        while (token.is(clang::tok::comment))
            next();

        if (token.isNot(clang::tok::hash) || !token.isAtStartOfLine())
            return includes;

        next();

        if (token.isNot(clang::tok::raw_identifier) || token.isAtStartOfLine()
            || token.getRawIdentifier() != "include")
            return includes;

        next();

        if (token.isAtStartOfLine())
            return includes;

        const auto start = getOffset();
        const auto isQuoted = token.is(clang::tok::string_literal);

        if (!isQuoted)
        {
            const auto end = source.find_first_of(">\r\n", start);

            if (source[start] != '<' || end == llvm::StringRef::npos
                || source[end] != '>')
                return includes;

            lexer.seek(static_cast<unsigned>(end) + 1, false);
        }

        const auto name = source.slice(start, lexer.getCurrentBufferOffset());
        next();

        while (token.is(clang::tok::comment) && !token.isAtStartOfLine())
            next();

        if (token.isNot(clang::tok::eof) && !token.isAtStartOfLine())
            return includes;

        includes.text += ("#include " + name + "\n").str();
        includes.size = getOffset();
        includes.hasQuoted |= isQuoted;
    }
}

std::optional<LeadingIncludes>
    readLeadingIncludes(llvm::StringRef path, const clang::LangOptions& language)
{
    auto source = llvm::MemoryBuffer::getFile(path);

    if (!source)
        return std::nullopt;

    auto includes = findLeadingIncludes((*source)->getBuffer(), language);

    if (includes.size == 0)
        return std::nullopt;

    return includes;
}

// Names and looks of the output, which a precompiled header does not depend on.
bool changesOnlyOutput(const llvm::opt::Arg& argument)
{
    namespace options = clang::options;

    switch (argument.getOption().getID())
    {
        case options::OPT_INPUT:
        case options::OPT_o:
        case options::OPT_main_file_name:
        case options::OPT_dumpdir:
        case options::OPT_object_file_name_EQ:
        case options::OPT_stack_usage_file:
        case options::OPT_fmessage_length_EQ:
        case options::OPT_fcolor_diagnostics:
        case options::OPT_fansi_escape_codes:
            return true;
        default:
            return false;
    }
}

std::optional<CacheKeys> getKeys(const CompileJob& job,
                                 const LeadingIncludes& includes,
                                 const CompileCache& cache)
{
    auto key = cache.startKey();
    key.add("precompiled includes");
    key.add(includes.text);

    // Quoted #includes are looked up beside the source. Visual C++ does so even for
    // those in headers. InputRecorder notices when one is, and the result is not
    // portable then.
    auto folder = llvm::SmallString<256> {};

    if (includes.hasQuoted || job.invocation.getLangOpts().MSVCCompat)
    {
        folder = job.source;

        if (llvm::sys::fs::make_absolute(folder))
            return std::nullopt;

        llvm::sys::path::remove_filename(folder);
    }

    return makeKeys(job, key, changesOnlyOutput, folder);
}

// Precompiles a source into memory, where a full disk is no problem.
class PrecompileAction final : public clang::ASTFrontendAction
{
public:
    explicit PrecompileAction(std::shared_ptr<clang::PCHBuffer> resultToUse)
        : result(std::move(resultToUse))
    {
    }

    clang::TranslationUnitKind getTranslationUnitKind() override
    {
        return clang::TU_Prefix;
    }

    bool hasASTFileSupport() const override { return false; }

protected:
    bool BeginSourceFileAction(clang::CompilerInstance& compiler) override
    {
        compiler.getLangOpts().CompilingPCH = true;

        return ASTFrontendAction::BeginSourceFileAction(compiler);
    }

    std::unique_ptr<clang::ASTConsumer>
        CreateASTConsumer(clang::CompilerInstance& compiler,
                          llvm::StringRef) override
    {
        return std::make_unique<clang::PCHGenerator>(
            compiler.getPreprocessor(),
            compiler.getModuleCache(),
            "",
            "",
            result,
            compiler.getCodeGenOpts(),
            compiler.getFrontendOpts().ModuleFileExtensions,
            false,
            false);
    }

private:
    std::shared_ptr<clang::PCHBuffer> result;
};

constexpr auto precompiledExtension = ".pch";

std::optional<CompileCache::Entry>
    precompile(const CompileJob& job,
               const LeadingIncludes& includes,
               const CacheKeys& keys,
               const CompileCache& cache,
               const std::shared_ptr<InputRecorder>& inputs)
{
    const auto start = std::chrono::system_clock::now();

    // In place of the source, whose folder quoted #includes need.
    auto text = llvm::MemoryBuffer::getMemBuffer(includes.text, job.source);
    auto counter = clang::DiagnosticConsumer {};
    auto result = std::make_shared<clang::PCHBuffer>();
    const auto state = std::make_shared<PrecompiledState>();

    auto options = std::make_shared<clang::CompilerInvocation>(job.invocation);
    options->getFrontendOpts().ModuleFileExtensions.push_back(state);
    options->getPreprocessorOpts().addRemappedFile(job.source, text.get());
    options->getPreprocessorOpts().RetainRemappedFileBuffers = true;
    options->getLangOpts().PCHInstantiateTemplates = true;

    auto compiler = std::make_unique<clang::CompilerInstance>(std::move(options));
    compiler->createVirtualFileSystem(llvm::vfs::getRealFileSystem(), &counter);
    compiler->createDiagnostics(&counter, false);
    compiler->addDependencyCollector(inputs);

    auto silence = llvm::raw_null_ostream {};
    compiler->setVerboseOutputStream(silence);

    auto action = std::make_unique<PrecompileAction>(result);
    const auto succeeded = compiler->ExecuteAction(*action) && result->IsComplete;
    const auto isFatal = compiler->getDiagnostics().hasFatalErrorOccurred();

    release(std::move(action), job);
    release(std::move(compiler), job);

    // A missing header for one: no change of the others tells when it is there.
    if (isFatal)
        return std::nullopt;

    const auto dependencies = inputs->examine(start);

    if (!dependencies)
        return std::nullopt;

    const auto isUsable = succeeded && state->isComplete()
                          && counter.getNumWarnings() == 0
                          && !inputs->usesSourceName() && !inputs->isVolatile();
    const auto content = isUsable ? llvm::toStringRef(result->Data) : "";

    return cache.store(keys.choose(inputs->isPortable()),
                       precompiledExtension,
                       content,
                       *dependencies);
}

// Prints like clang, and notices when that is not what a compilation without the
// precompiled header would print: positions in it have other names and, for its
// source, are of the one it was made for.
class PrecompiledDiagnosticPrinter final : public clang::TextDiagnosticPrinter
{
public:
    using TextDiagnosticPrinter::TextDiagnosticPrinter;

    void HandleDiagnostic(clang::DiagnosticsEngine::Level level,
                          const clang::Diagnostic& diagnostic) override
    {
        check(level, diagnostic);
        TextDiagnosticPrinter::HandleDiagnostic(level, diagnostic);
    }

    bool isSameAsWithout() const { return isSame; }
    bool isPrecompiledFileBroken() const { return isBroken; }

private:
    void check(clang::DiagnosticsEngine::Level level,
               const clang::Diagnostic& diagnostic)
    {
        if (diagnostic.getID() == clang::diag::fatal_too_many_errors)
            return;

        if (!diagnostic.hasSourceManager() || diagnostic.getLocation().isInvalid())
        {
            isSame = false;
            isBroken |= level >= clang::DiagnosticsEngine::Error;
            return;
        }

        const auto& sources = diagnostic.getSourceManager();
        auto isOwn = [&](clang::SourceLocation location)
        { return isInSource(location, sources); };

        isSame &= isOwn(diagnostic.getLocation());

        for (const auto& range: diagnostic.getRanges())
            isSame &= isOwn(range.getBegin()) && isOwn(range.getEnd());

        for (const auto& fix: diagnostic.getFixItHints())
            isSame &=
                isOwn(fix.RemoveRange.getBegin()) && isOwn(fix.RemoveRange.getEnd());

        // Types without a name are printed with their position.
        auto message = llvm::SmallString<256> {};
        diagnostic.FormatDiagnostic(message);

        for (const auto* unnamed: {"(lambda at ", "(unnamed ", "(anonymous "})
            isSame &= !message.contains(unnamed);
    }

    static bool isInSource(clang::SourceLocation location,
                           const clang::SourceManager& sources)
    {
        while (location.isValid())
        {
            if (sources.isLoadedSourceLocation(location))
                return false;

            if (location.isFileID())
                return true;

            const auto expansion = sources.getImmediateExpansionRange(location);

            if (!isInSource(sources.getImmediateSpellingLoc(location), sources)
                || sources.isLoadedSourceLocation(expansion.getEnd()))
                return false;

            location = expansion.getBegin();
        }

        return true;
    }

    bool isSame = true;
    bool isBroken = false;
};

std::optional<CompileResult> compileWith(const CompileCache::Entry& precompiled,
                                         const LeadingIncludes& includes,
                                         const CompileJob& job,
                                         const CompileCache& cache)
{
    auto options = std::make_shared<clang::CompilerInvocation>(job.invocation);
    const auto state = std::make_shared<PrecompiledState>();
    options->getFrontendOpts().ModuleFileExtensions.push_back(state);

    // The file is used the way clangd uses its "preamble": it stands for the first
    // bytes of the source, which are skipped. So each header is included exactly once,
    // also one without an include guard. The cache has checked the headers.
    auto& preprocessor = options->getPreprocessorOpts();
    preprocessor.ImplicitPCHInclude = precompiled.file;
    preprocessor.PrecompiledPreambleBytes = {includes.size, true};
    preprocessor.DisablePCHOrModuleValidation =
        clang::DisableValidationForModuleKind::PCH;
    preprocessor.UsePredefines = false;

    const auto hasColors =
        options->getDiagnosticOpts().showColors(llvm::errs().has_colors());
    auto messages = std::string {};
    auto stream = llvm::raw_string_ostream {messages};
    auto inputs = std::make_shared<InputRecorder>(job);

    auto compiler = std::make_unique<clang::CompilerInstance>(std::move(options));
    auto printer =
        PrecompiledDiagnosticPrinter {stream, compiler->getDiagnosticOpts()};
    compiler->createVirtualFileSystem(llvm::vfs::getRealFileSystem(), &printer);
    compiler->createDiagnostics(&printer, false);
    compiler->setVerboseOutputStream(stream);
    compiler->addDependencyCollector(inputs);
    compiler->addDependencyCollector(state->makeStarter());

    const auto succeeded = clang::ExecuteCompilerInvocation(compiler.get());

    release(std::move(compiler), job);

    if (printer.isPrecompiledFileBroken())
        cache.remove(precompiled.key);

    // With a precompiled header, clang does not color the source that it quotes.
    const auto hasLostColors = hasColors && !messages.empty();

    if (!printer.isSameAsWithout() || hasLostColors
        || (!succeeded && messages.empty()))
        return std::nullopt;

    llvm::errs() << messages;

    auto result = CompileResult {};
    result.exitCode = succeeded ? 0 : 1;
    result.hasMessages = !messages.empty();
    result.inputs = std::move(inputs);
    result.precompiledInputs = precompiled.dependencies;

    return result;
}

// Says nothing about a crash or a fatal error, which a compilation without the
// precompiled header may not have, and returns whether there was none.
bool runGuarded(llvm::function_ref<void()> action)
{
    auto leave = [](void*, const char*, bool) { llvm::sys::Process::Exit(1); };
    llvm::install_fatal_error_handler(leave);

    auto context = llvm::CrashRecoveryContext {};
    const auto succeeded = context.RunSafely(action);

    llvm::remove_fatal_error_handler();

    // Removes half written files.
    if (!succeeded)
        llvm::sys::RunInterruptHandlers();

    return succeeded;
}

CompileResult makeCrashed()
{
    auto result = CompileResult {};
    result.hasCrashed = true;

    return result;
}
} // namespace

std::optional<CompileResult>
    compileWithPrecompiledIncludes(const CompileJob& job, const CompileCache& cache)
{
    const auto& language = job.invocation.getLangOpts();

    if (!language.CPlusPlus)
        return std::nullopt;

    const auto includes = readLeadingIncludes(job.source, language);

    if (!includes)
        return std::nullopt;

    const auto keys = getKeys(job, *includes, cache);

    if (!keys)
        return std::nullopt;

    auto entry = cache.find(*keys);

    if (!entry)
    {
        const auto start = std::chrono::system_clock::now();
        const auto inputs = std::make_shared<InputRecorder>(job);

        if (!runGuarded(
                [&] { entry = precompile(job, *includes, *keys, cache, inputs); }))
        {
            // Not again before one of the headers up to the crash has changed.
            if (const auto read =
                    examineDependencies(inputs->getDependencies(), start))
                cache.store(keys->local, precompiledExtension, "", *read);

            return makeCrashed();
        }
    }

    if (!entry || entry->file.empty())
        return std::nullopt;

    // Precompiling takes long enough for the user to save the source again.
    const auto current = readLeadingIncludes(job.source, language);

    if (!current || current->text != includes->text)
        return std::nullopt;

    auto result = std::optional<CompileResult> {};

    if (!runGuarded([&] { result = compileWith(*entry, *current, job, cache); }))
    {
        cache.remove(entry->key);
        return makeCrashed();
    }

    if (result)
        result->isPrecompiledPortable = entry->key == keys->portable;

    return result;
}
} // namespace EmbeddedCompiler::Toolchain
