#include "CompileJob.h"

#include <clang/Basic/Diagnostic.h>
#include <clang/Basic/DiagnosticIDs.h>
#include <clang/Basic/DiagnosticOptions.h>
#include <clang/Basic/FileEntry.h>
#include <clang/Basic/SourceManager.h>
#include <clang/Lex/HeaderSearch.h>
#include <clang/Lex/HeaderSearchOptions.h>
#include <clang/Lex/PPCallbacks.h>
#include <clang/Lex/Preprocessor.h>
#include <clang/Lex/PreprocessorOptions.h>
#include <clang/Options/Options.h>
#include <llvm/ADT/STLExtras.h>
#include <llvm/ADT/SmallString.h>
#include <llvm/Option/ArgList.h>
#include <llvm/Option/OptTable.h>
#include <llvm/Support/FileSystem.h>
#include <llvm/Support/MemoryBuffer.h>
#include <llvm/Support/Path.h>

namespace EmbeddedCompiler::Toolchain
{
namespace
{
namespace options = clang::options;
namespace path = llvm::sys::path;

bool compilesToAnObject(const clang::FrontendOptions& frontend)
{
    if (frontend.ProgramAction != clang::frontend::EmitObj
        || frontend.Inputs.size() != 1)
        return false;

    const auto& input = frontend.Inputs.front();
    const auto kind = input.getKind();
    const auto language = kind.getLanguage();
    const auto isSupported =
        language == clang::Language::C || language == clang::Language::CXX
        || language == clang::Language::ObjC || language == clang::Language::ObjCXX;

    return isSupported && input.isFile() && input.getFile() != "-"
           && !input.isSystem() && kind.getFormat() == clang::InputKind::Source
           && !kind.isPreprocessed() && !kind.isHeader() && !kind.isHeaderUnit();
}

// Whether the job reads or writes what a cached result changes: other precompiled
// files, or lists of the headers and macros that were used.
bool hasConflictingOptions(const clang::CompilerInvocation& invocation)
{
    const auto& frontend = invocation.getFrontendOpts();
    const auto& preprocessor = invocation.getPreprocessorOpts();
    const auto& search = invocation.getHeaderSearchOpts();
    const auto& lists = invocation.getDependencyOutputOpts();
    const auto& codeGen = invocation.getCodeGenOpts();
    const auto& diagnostics = invocation.getDiagnosticOpts();

    // C++20 alone turns LangOptions::Modules on.
    const auto hasPrecompiled =
        invocation.getLangOpts().ClangModules || !frontend.ModuleFiles.empty()
        || !frontend.ASTMergeFiles.empty() || !search.PrebuiltModuleFiles.empty()
        || !search.PrebuiltModulePaths.empty()
        || !preprocessor.ImplicitPCHInclude.empty()
        || !preprocessor.ChainedIncludes.empty()
        || !preprocessor.PCHThroughHeader.empty() || preprocessor.PCHWithHdrStop
        || preprocessor.PrecompiledPreambleBytes.first != 0;

    const auto changesInput =
        !preprocessor.Includes.empty() || !preprocessor.MacroIncludes.empty()
        || !preprocessor.RemappedFiles.empty() || !search.VFSOverlayFiles.empty()
        || !invocation.getFileSystemOpts().WorkingDir.empty()
        || !frontend.Plugins.empty() || !frontend.AddPluginActions.empty();

    const auto writesLists =
        !lists.OutputFile.empty() || !lists.HeaderIncludeOutputFile.empty()
        || !lists.DOTOutputFile.empty() || !lists.ModuleDependencyOutputDir.empty()
        || lists.ShowHeaderIncludes
        || lists.ShowIncludesDest != clang::ShowIncludesDestination::None
        || codeGen.CoverageMapping || codeGen.MacroDebugInfo;

    const auto reportsMore =
        search.Verbose || frontend.ShowStats || frontend.ShowHelp
        || frontend.ShowVersion || !frontend.StatsFile.empty()
        || !frontend.TimeTracePath.empty() || codeGen.TimePasses
        || diagnostics.VerifyDiagnostics || !diagnostics.DiagnosticLogFile.empty()
        || !diagnostics.DiagnosticSerializationFile.empty()
        || diagnostics.getFormat() == clang::DiagnosticOptions::SARIF;

    return hasPrecompiled || changesInput || writesLists || reportsMore;
}

// Whether headers are found in the same places from every working folder, and the
// result does not name that folder.
bool canBePortable(const clang::CompilerInvocation& invocation)
{
    const auto& search = invocation.getHeaderSearchOpts();
    const auto isAbsolute = [](llvm::StringRef name)
    { return path::is_absolute(name); };

    // Of a job without one, and not absolute on Windows.
    constexpr auto defaultSysroot = llvm::StringLiteral {"/"};

    return invocation.getCodeGenOpts().getDebugInfo()
               == llvm::codegenoptions::NoDebugInfo
           && invocation.getLangOpts().OpenMP == 0
           && (search.Sysroot.empty() || search.Sysroot == defaultSysroot
               || isAbsolute(search.Sysroot))
           && llvm::all_of(search.UserEntries,
                           [&](const auto& entry) { return isAbsolute(entry.Path); })
           && llvm::all_of(invocation.getPreprocessorOpts().EmbedEntries,
                           isAbsolute);
}

// These only reach debug information and coverage.
bool namesWorkingFolder(const llvm::opt::Arg& argument)
{
    const auto& option = argument.getOption();

    return option.matches(options::OPT_fdebug_compilation_dir_EQ)
           || option.matches(options::OPT_fcoverage_compilation_dir_EQ);
}
} // namespace

bool mayReadFilesInAssembler(llvm::StringRef text)
{
    return text.contains(".incbin") || text.contains(".include");
}

std::optional<CompileJob> parseCompileJob(llvm::ArrayRef<const char*> arguments)
{
    if (arguments.size() < 2 || llvm::StringRef {arguments[1]} != "-cc1")
        return std::nullopt;

    auto diagnosticOptions = clang::DiagnosticOptions {};
    auto counter = clang::DiagnosticConsumer {};
    auto diagnostics = clang::DiagnosticsEngine {
        clang::DiagnosticIDs::create(), diagnosticOptions, &counter, false};
    auto job = CompileJob {arguments, {}, {}};

    const auto parsed = clang::CompilerInvocation::CreateFromArgs(
        job.invocation, arguments.drop_front(), diagnostics, arguments.front());

    if (!parsed || counter.getNumErrors() + counter.getNumWarnings() > 0
        || !compilesToAnObject(job.invocation.getFrontendOpts())
        || hasConflictingOptions(job.invocation))
        return std::nullopt;

    job.source = job.invocation.getFrontendOpts().Inputs.front().getFile().str();

    return job;
}

std::optional<CacheKeys> makeKeys(const CompileJob& job,
                                  const CacheKey& start,
                                  ArgumentPredicate isLeftOut,
                                  llvm::StringRef sourceFolder)
{
    auto missingIndex = 0u;
    auto missingCount = 0u;
    const auto parsed = clang::getDriverOptTable().ParseArgs(
        job.arguments.drop_front(),
        missingIndex,
        missingCount,
        llvm::opt::Visibility {options::CC1Option});

    // Relative paths, also those in the arguments, start here.
    auto folder = llvm::SmallString<256> {};

    if (llvm::sys::fs::current_path(folder))
        return std::nullopt;

    auto portable = start;
    auto local = start;
    portable.add("any folder");
    local.add(folder);
    local.add(sourceFolder);

    for (const auto* argument: parsed)
    {
        if (isLeftOut(*argument))
            continue;

        const auto text = argument->getAsString(parsed);
        local.add(text);

        if (!namesWorkingFolder(*argument))
            portable.add(text);
    }

    auto keys = CacheKeys {{}, local.finish()};

    if (canBePortable(job.invocation))
        keys.portable = portable.finish();

    return keys;
}

class InputRecorder::Watcher final : public clang::PPCallbacks
{
public:
    Watcher(InputRecorder& recorderToUse, clang::Preprocessor& preprocessorToUse)
        : recorder(recorderToUse)
        , preprocessor(preprocessorToUse)
    {
    }

    void MacroExpands(const clang::Token& name,
                      const clang::MacroDefinition&,
                      clang::SourceRange,
                      const clang::MacroArgs*) override
    {
        const auto text = name.getIdentifierInfo()->getName();

        recorder.dependsOnTime |=
            text == "__DATE__" || text == "__TIME__" || text == "__TIMESTAMP__";
        recorder.hasSourceName |= text == "__BASE_FILE__";
    }

    void InclusionDirective(clang::SourceLocation location,
                            const clang::Token&,
                            llvm::StringRef name,
                            bool isAngled,
                            clang::CharSourceRange,
                            clang::OptionalFileEntryRef file,
                            llvm::StringRef,
                            llvm::StringRef,
                            const clang::Module*,
                            bool,
                            clang::SrcMgr::CharacteristicKind) override
    {
        noteLookup(location, name, isAngled, file);
    }

    void EmbedDirective(clang::SourceLocation location,
                        llvm::StringRef name,
                        bool isAngled,
                        clang::OptionalFileEntryRef file,
                        const clang::LexEmbedParametersResult&) override
    {
        noteLookup(location, name, isAngled, file);
    }

    void HasEmbed(clang::SourceLocation location,
                  llvm::StringRef name,
                  bool isAngled,
                  clang::OptionalFileEntryRef file) override
    {
        noteLookup(location, name, isAngled, file);
        recorder.hasUnknownInputs |= !file;
    }

    void HasInclude(clang::SourceLocation location,
                    llvm::StringRef name,
                    bool isAngled,
                    clang::OptionalFileEntryRef file,
                    clang::SrcMgr::CharacteristicKind) override
    {
        noteLookup(location, name, isAngled, file);

        if (!file)
            noteAbsent(location, name, isAngled);
    }

private:
    clang::OptionalFileEntryRef getIncluder(clang::SourceLocation location) const
    {
        const auto& sources = preprocessor.getSourceManager();

        return sources.getFileEntryRefForID(
            sources.getFileID(sources.getExpansionLoc(location)));
    }

    // A name in quotes is looked up beside the file it is in, and Visual C++ goes on
    // beside the files that include that one, up to the source.
    void noteLookup(clang::SourceLocation location,
                    llvm::StringRef name,
                    bool isAngled,
                    clang::OptionalFileEntryRef file)
    {
        if (isAngled)
            return;

        const auto& sources = preprocessor.getSourceManager();

        recorder.dependsOnFolder |=
            sources.isWrittenInMainFile(sources.getExpansionLoc(location))
            || (recorder.looksBesideIncluders
                && !isBesideIncluder(location, name, file));
    }

    // Whether the first folder has it, which the name can start with a part of:
    // "CodeAnalysis/sourceannotations.h" in Visual C++'s sal.h.
    bool isBesideIncluder(clang::SourceLocation location,
                          llvm::StringRef name,
                          clang::OptionalFileEntryRef file) const
    {
        const auto includer = getIncluder(location);

        if (!file || !includer)
            return false;

        auto expected = llvm::SmallString<256> {includer->getDir().getName()};
        path::append(expected, name);
        const auto found =
            preprocessor.getFileManager().getOptionalFileRef(expected);

        return found && &found->getFileEntry() == &file->getFileEntry();
    }

    // Lists where the header would have been found.
    void noteAbsent(clang::SourceLocation location,
                    llvm::StringRef name,
                    bool isAngled)
    {
        const auto& search = std::as_const(preprocessor.getHeaderSearchInfo());

        for (const auto& folder: search.search_dir_range())
        {
            if (folder.isNormalDir())
                addAbsent(folder.getName(), name);

            if (folder.isFramework() && name.contains('/'))
            {
                const auto [framework, header] = name.split('/');
                auto bundle = llvm::SmallString<256> {folder.getName()};
                path::append(bundle, framework + ".framework");

                for (const auto* part: {"Headers", "PrivateHeaders"})
                {
                    auto headers = bundle;
                    path::append(headers, part);
                    addAbsent(headers, header);
                }
            }
        }

        const auto includer = getIncluder(location);

        if (!isAngled && includer)
            addAbsent(path::parent_path(includer->getName()), name);

        recorder.hasUnknownInputs |= !isAngled && recorder.looksBesideIncluders;
    }

    // One that is there was left out for another reason, as __has_include_next does.
    void addAbsent(llvm::StringRef folder, llvm::StringRef name)
    {
        auto file = llvm::SmallString<256> {folder};
        path::append(file, name);

        if (!llvm::sys::fs::exists(file))
            recorder.absentFiles.push_back(std::string {file});
    }

    InputRecorder& recorder;
    clang::Preprocessor& preprocessor;
};

InputRecorder::InputRecorder(const CompileJob& job)
    : source(path::remove_leading_dotslash(job.source))
    , looksBesideIncluders(job.invocation.getLangOpts().MSVCCompat)
{
    for (const auto& file: job.invocation.getDependencyOutputOpts().ExtraDeps)
        extraFiles.push_back(file.first);
}

std::optional<Dependencies>
    InputRecorder::examine(llvm::sys::TimePoint<> since) const
{
    auto dependencies = examineDependencies(getDependencies(), since);
    auto extra = examineDependencies(extraFiles, since);

    if (!dependencies || !extra)
        return std::nullopt;

    llvm::append_range(*dependencies, *extra);

    for (const auto& file: absentFiles)
        dependencies->push_back({file, Dependency::absent, 0});

    return dependencies;
}

bool InputRecorder::isVolatile() const
{
    const auto mayReadMore = [](const std::string& file)
    {
        const auto buffer = llvm::MemoryBuffer::getFile(file);
        return !buffer || mayReadFilesInAssembler((*buffer)->getBuffer());
    };

    // Who includes the source again gets only its start while that is precompiled.
    return dependsOnTime || hasUnknownInputs || timesEntered > 1
           || llvm::any_of(getDependencies(), mayReadMore);
}

bool InputRecorder::isPortable() const
{
    const auto isAbsolute = [](llvm::StringRef name)
    { return path::is_absolute(name); };

    return !dependsOnFolder && llvm::all_of(getDependencies(), isAbsolute)
           && llvm::all_of(absentFiles, isAbsolute);
}

void InputRecorder::attachToPreprocessor(clang::Preprocessor& preprocessor)
{
    DependencyCollector::attachToPreprocessor(preprocessor);
    preprocessor.addPPCallbacks(std::make_unique<Watcher>(*this, preprocessor));
}

bool InputRecorder::sawDependency(
    llvm::StringRef name, bool, bool, bool, bool, bool isMissing)
{
    if (name == source)
    {
        ++timesEntered;
        return false;
    }

    return !isMissing;
}
} // namespace EmbeddedCompiler::Toolchain
