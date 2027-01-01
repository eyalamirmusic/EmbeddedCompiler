#include "CachedCompile.h"

#include "CompileJob.h"
#include "PrecompiledIncludes.h"

#include <clang/Basic/Diagnostic.h>
#include <clang/Basic/DiagnosticFrontend.h>
#include <clang/Frontend/CompilerInstance.h>
#include <clang/Frontend/TextDiagnosticPrinter.h>
#include <clang/FrontendTool/Utils.h>
#include <clang/Options/Options.h>
#include <llvm/ADT/STLExtras.h>
#include <llvm/ADT/SmallString.h>
#include <llvm/Support/CommandLine.h>
#include <llvm/Support/Error.h>
#include <llvm/Support/ErrorHandling.h>
#include <llvm/Support/FileSystem.h>
#include <llvm/Support/IOSandbox.h>
#include <llvm/Support/MemoryBuffer.h>
#include <llvm/Support/Path.h>
#include <llvm/Support/Process.h>
#include <llvm/Support/Signals.h>
#include <llvm/Support/TargetSelect.h>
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
void initializeTargets()
{
    llvm::InitializeAllTargets();
    llvm::InitializeAllTargetMCs();
    llvm::InitializeAllAsmPrinters();
    llvm::InitializeAllAsmParsers();
}

// LLVM's own options can also print or write files. These only change the code, and
// every compilation for the web has some of them.
bool onlyChangesCode(llvm::StringRef llvmOption)
{
    return llvmOption == "-wasm-enable-eh" || llvmOption == "-wasm-enable-sjlj"
           || llvmOption == "-wasm-use-legacy-eh=false";
}

// Whether the job writes, prints or reads more than a cached object file can stand for.
bool doesMoreThanCompile(const clang::CompilerInvocation& invocation)
{
    const auto& frontend = invocation.getFrontendOpts();
    const auto& codeGen = invocation.getCodeGenOpts();
    const auto& language = invocation.getLangOpts();

    const auto writesMore =
        !codeGen.SplitDwarfFile.empty() || !codeGen.SplitDwarfOutput.empty()
        || !codeGen.CoverageNotesFile.empty() || !codeGen.CoverageDataFile.empty()
        || !codeGen.OptRecordFile.empty() || !codeGen.StackUsageFile.empty()
        || !codeGen.SaveTempsFilePrefix.empty()
        || !codeGen.ThinLinkBitcodeFile.empty()
        || !codeGen.DIBugsReportFilePath.empty() || !codeGen.AsSecureLogFile.empty()
        || !frontend.ModuleOutputPath.empty();

    const auto printsMore =
        language.DumpRecordLayouts || language.DumpRecordLayoutsSimple
        || language.DumpRecordLayoutsCanonical || language.DumpRecordLayoutsComplete
        || language.DumpVTableLayouts
        || !llvm::all_of(frontend.LLVMArgs, onlyChangesCode);

    const auto readsMore =
        !codeGen.ProfileInstrumentUsePath.empty()
        || !codeGen.SampleProfileFile.empty()
        || !codeGen.MemoryProfileUsePath.empty()
        || !codeGen.ProfileRemappingFile.empty() || !codeGen.ThinLTOIndexFile.empty()
        || !codeGen.LinkBitcodeFiles.empty() || !codeGen.PassPlugins.empty()
        || !codeGen.CudaGpuBinaryFileName.empty()
        || !codeGen.MSSecureHotPatchFunctionsFile.empty()
        || !language.RandstructSeed.empty() || !language.OMPHostIRFile.empty()
        || language.APINotes || language.APINotesModules;

    return writesMore || printsMore || readsMore;
}

bool isTemporary(llvm::StringRef file)
{
    auto folder = llvm::SmallString<256> {};
    llvm::sys::path::system_temp_directory(true, folder);

    return file.starts_with(folder);
}

bool canCacheObject(const CompileJob& job)
{
    const auto& output = job.invocation.getFrontendOpts().OutputFile;

    if (output.empty() || output == "-" || doesMoreThanCompile(job.invocation))
        return false;

    // CodeView names the object file, and a temporary one never has the same name.
    return !job.invocation.getCodeGenOpts().EmitCodeView || !isTemporary(output);
}

// Leaves out how the object file is called, unless that is in its CodeView, and the
// looks of messages, since only compilations without any are stored.
std::optional<CacheKeys> getObjectKeys(const CompileJob& job,
                                       llvm::StringRef source,
                                       const CompileCache& cache)
{
    namespace options = clang::options;

    auto key = cache.startKey();
    key.add("object");
    key.add(source);

    const auto namesOutput =
        bool {job.invocation.getCodeGenOpts().EmitCodeView != 0};
    auto isLeftOut = [&](const llvm::opt::Arg& argument)
    {
        switch (argument.getOption().getID())
        {
            case options::OPT_o:
            case options::OPT_object_file_name_EQ:
                return !namesOutput;
            case options::OPT_dumpdir:
            case options::OPT_fmessage_length_EQ:
            case options::OPT_fcolor_diagnostics:
            case options::OPT_fansi_escape_codes:
                return true;
            default:
                return false;
        }
    };

    return makeKeys(job, key, isLeftOut);
}

bool copyObject(const CompileCache::Entry& entry,
                const std::string& output,
                const CompileCache& cache)
{
    const auto object = cache.read(entry);

    if (object == nullptr)
        return false;

    auto error = llvm::writeToOutput(output,
                                     [&](llvm::raw_ostream& stream)
                                     {
                                         stream << object->getBuffer();
                                         return llvm::Error::success();
                                     });
    const auto succeeded = !error;
    llvm::consumeError(std::move(error));

    return succeeded;
}

class CountingPrinter final : public clang::TextDiagnosticPrinter
{
public:
    using TextDiagnosticPrinter::TextDiagnosticPrinter;

    void HandleDiagnostic(clang::DiagnosticsEngine::Level level,
                          const clang::Diagnostic& diagnostic) override
    {
        hasPrinted = true;
        TextDiagnosticPrinter::HandleDiagnostic(level, diagnostic);
    }

    bool hasMessages() const { return hasPrinted; }

private:
    bool hasPrinted = false;
};

// Does what clang's own handler does.
void handleFatalError(void* data, const char* message, bool generateCrashReport)
{
    auto& diagnostics = *static_cast<clang::DiagnosticsEngine*>(data);
    diagnostics.Report(clang::diag::err_fe_error_backend) << message;
    llvm::sys::RunInterruptHandlers();

    constexpr auto softwareError = 70;
    llvm::sys::Process::Exit(generateCrashReport ? softwareError : 1);
}

// What runCc1() does, and notes the headers.
CompileResult compile(const CompileJob& job)
{
    auto result = CompileResult {};
    result.inputs = std::make_shared<InputRecorder>(job);

    auto compiler = std::make_unique<clang::CompilerInstance>(
        std::make_shared<clang::CompilerInvocation>(job.invocation));
    auto printer = CountingPrinter {llvm::errs(), compiler->getDiagnosticOpts()};
    compiler->createVirtualFileSystem(llvm::vfs::getRealFileSystem(), &printer);
    compiler->createDiagnostics(&printer, false);
    compiler->addDependencyCollector(result.inputs);

    llvm::install_fatal_error_handler(handleFatalError, &compiler->getDiagnostics());
    const auto succeeded = clang::ExecuteCompilerInvocation(compiler.get());
    llvm::remove_fatal_error_handler();

    release(std::move(compiler), job);

    result.exitCode = succeeded ? 0 : 1;
    result.hasMessages = printer.hasMessages();

    return result;
}

void storeObject(const CompileJob& job,
                 const CompileResult& result,
                 llvm::StringRef source,
                 const CacheKeys& keys,
                 llvm::sys::TimePoint<> start,
                 const CompileCache& cache)
{
    // No hit may hide a message.
    if (result.exitCode != 0 || result.hasMessages || result.inputs->isVolatile()
        || mayReadFilesInAssembler(source))
        return;

    auto dependencies = result.inputs->examine(start);

    // The user may have saved it again.
    const auto current = llvm::MemoryBuffer::getFile(job.source);

    if (!dependencies || !examineDependencies(job.source, start) || !current
        || (*current)->getBuffer() != source)
        return;

    llvm::append_range(*dependencies, result.precompiledInputs);

    const auto object =
        llvm::MemoryBuffer::getFile(job.invocation.getFrontendOpts().OutputFile);

    if (!object || (*object)->getBufferSize() == 0)
        return;

    const auto isPortable =
        result.inputs->isPortable() && result.isPrecompiledPortable;

    cache.store(
        keys.choose(isPortable), ".o", (*object)->getBuffer(), *dependencies);
}

CachedCompile toCachedCompile(const CompileResult& result)
{
    if (result.hasCrashed)
        return CachedCompile::crashed;

    return result.exitCode == 0 ? CachedCompile::succeeded : CachedCompile::failed;
}
} // namespace

CachedCompile runCc1WithCache(const llvm::SmallVectorImpl<const char*>& arguments,
                              const CompileCache& cache)
{
    auto access = llvm::sys::sandbox::scopedDisable();

    llvm::cl::ResetAllOptionOccurrences();
    initializeTargets();

    const auto start = std::chrono::system_clock::now();
    const auto job = parseCompileJob(arguments);

    if (!job)
        return CachedCompile::notPossible;

    // A copy, since the file can change.
    const auto source = llvm::MemoryBuffer::getFile(job->source, false, false, true);
    auto keys = std::optional<CacheKeys> {};

    if (source && canCacheObject(*job))
        keys = getObjectKeys(*job, (*source)->getBuffer(), cache);

    if (keys)
        if (const auto entry = cache.find(*keys))
            if (copyObject(
                    *entry, job->invocation.getFrontendOpts().OutputFile, cache))
                return CachedCompile::succeeded;

    auto result = compileWithPrecompiledIncludes(*job, cache);

    if (!result && !keys)
        return CachedCompile::notPossible;

    if (!result)
        result = compile(*job);

    if (!result->hasCrashed && keys)
        storeObject(*job, *result, (*source)->getBuffer(), *keys, start, cache);

    return toCachedCompile(*result);
}
} // namespace EmbeddedCompiler::Toolchain
