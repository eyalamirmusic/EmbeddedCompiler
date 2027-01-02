#include "CompileCache.h"

#include <clang/Basic/Version.h>
#include <llvm/ADT/STLExtras.h>
#include <llvm/ADT/SmallString.h>
#include <llvm/ADT/StringExtras.h>
#include <llvm/Support/CachePruning.h>
#include <llvm/Support/Error.h>
#include <llvm/Support/FileSystem.h>
#include <llvm/Support/MemoryBuffer.h>
#include <llvm/Support/Path.h>
#include <llvm/Support/Process.h>
#include <llvm/Support/raw_ostream.h>
#include <llvm/Support/xxhash.h>

#include <chrono>
#include <utility>

#if LLVM_ON_UNIX
#include <unistd.h>
#endif

namespace EmbeddedCompiler::Toolchain
{
namespace
{
namespace fs = llvm::sys::fs;

constexpr auto listHeader = llvm::StringLiteral {"EmbeddedCompiler cache 2"};

// llvm::pruneCache() deletes only files that start with this.
constexpr auto filePrefix = "llvmcache-";

constexpr auto maximumSize = std::uint64_t {2} * 1024 * 1024 * 1024;

std::int64_t toNumber(llvm::sys::TimePoint<> time)
{
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
               time.time_since_epoch())
        .count();
}

std::uint64_t getChecksum(llvm::StringRef content)
{
    return llvm::xxh3_64bits(llvm::arrayRefFromStringRef(content).data(),
                             content.size());
}

std::optional<Dependency> examine(const std::string& path)
{
    auto status = fs::file_status {};

    if (fs::status(path, status) || fs::is_directory(status))
        return std::nullopt;

    return Dependency {
        path, status.getSize(), toNumber(status.getLastModificationTime())};
}

// What is loaded from the folder decides what is compiled, so that nobody else may
// be able to write there.
bool isPrivate([[maybe_unused]] const fs::file_status& status)
{
#if LLVM_ON_UNIX
    return status.getUser() == ::geteuid()
           && (status.permissions() & fs::others_write) == 0;
#else
    return true;
#endif
}

// When the folder is too large, llvm::pruneCache() first deletes what was read longest
// ago. Not every system keeps that time by itself.
void markAsUsed(const std::string& path)
{
    auto file = 0;
    auto status = fs::file_status {};

    if (fs::openFileForReadWrite(path, file, fs::CD_OpenExisting, fs::OF_None))
        return;

    if (!fs::status(file, status))
        fs::setLastAccessAndModificationTime(file,
                                             std::chrono::system_clock::now(),
                                             status.getLastModificationTime());

    llvm::sys::Process::SafelyCloseFileDescriptor(file);
}

// The text file of an entry: the header, the size, checksum and name of the result,
// and a line for each dependency.
struct EntryList
{
    std::string file;
    std::uint64_t size = 0;
    std::uint64_t checksum = 0;
    Dependencies dependencies;
};

std::optional<EntryList> readList(const std::string& path)
{
    auto buffer = llvm::MemoryBuffer::getFile(path);

    if (!buffer)
        return std::nullopt;

    auto [header, rest] = (*buffer)->getBuffer().split('\n');

    if (header != listHeader)
        return std::nullopt;

    auto list = EntryList {};
    auto [result, lines] = rest.split('\n');

    if (result.consumeInteger(10, list.size) || !result.consume_front(" ")
        || result.consumeInteger(10, list.checksum) || !result.consume_front(" "))
        return std::nullopt;

    list.file = result.str();

    while (!lines.empty())
    {
        auto [line, next] = lines.split('\n');
        auto dependency = Dependency {};

        if (line.consumeInteger(10, dependency.size) || !line.consume_front(" ")
            || line.consumeInteger(10, dependency.time) || !line.consume_front(" "))
            return std::nullopt;

        dependency.path = line.str();
        list.dependencies.push_back(std::move(dependency));
        lines = next;
    }

    return list;
}

std::optional<std::string> printDependencies(const Dependencies& dependencies)
{
    auto text = std::string {};

    for (const auto& dependency: dependencies)
    {
        if (llvm::StringRef {dependency.path}.contains('\n'))
            return std::nullopt;

        text += std::to_string(dependency.size) + ' '
                + std::to_string(dependency.time) + ' ' + dependency.path + '\n';
    }

    return text;
}

bool isUnchanged(const Dependency& dependency)
{
    const auto now = examine(dependency.path);

    if (dependency.size == Dependency::absent)
        return !now;

    return now && now->size == dependency.size && now->time == dependency.time;
}
} // namespace

std::optional<Dependencies> examineDependencies(llvm::ArrayRef<std::string> paths,
                                                llvm::sys::TimePoint<> since)
{
    auto dependencies = Dependencies {};

    for (const auto& path: paths)
    {
        auto dependency = examine(path);

        if (!dependency || dependency->time >= toNumber(since))
            return std::nullopt;

        dependencies.push_back(std::move(*dependency));
    }

    return dependencies;
}

void CacheKey::add(llvm::StringRef part)
{
    // The length keeps "ab", "c" apart from "a", "bc".
    hash.update(std::to_string(part.size()) + ':');
    hash.update(part);
}

std::string CacheKey::finish()
{
    constexpr auto length = std::size_t {40};

    return llvm::toHex(hash.final(), true).substr(0, length);
}

std::optional<CompileCache> CompileCache::open(llvm::StringRef folder,
                                               llvm::StringRef executable)
{
    auto path = llvm::SmallString<256> {folder};

    if (folder.empty() || fs::make_absolute(path)
        || fs::create_directories(path, true, fs::owner_all))
        return std::nullopt;

    auto status = fs::file_status {};

    if (fs::status(path, status) || !fs::is_directory(status) || !isPrivate(status)
        || fs::access(path, fs::AccessMode::Write))
        return std::nullopt;

    // The version stays the same from one build of the app to the next.
    const auto binary = examine(executable.str());

    if (!binary)
        return std::nullopt;

    auto cache = CompileCache {};
    cache.folder = std::string {path};
    cache.compiler = clang::getClangFullVersion() + ' '
                     + std::to_string(binary->size) + ' '
                     + std::to_string(binary->time);

    return cache;
}

CacheKey CompileCache::startKey() const
{
    auto key = CacheKey {};
    key.add(compiler);

    return key;
}

std::optional<CompileCache::Entry> CompileCache::find(const CacheKeys& keys) const
{
    if (!keys.portable.empty())
        if (auto entry = find(keys.portable))
            return entry;

    return find(keys.local);
}

std::optional<CompileCache::Entry> CompileCache::find(llvm::StringRef key) const
{
    const auto listPath = getListPath(key);
    auto list = readList(listPath);

    if (!list || !llvm::all_of(list->dependencies, isUnchanged))
        return std::nullopt;

    auto entry = Entry {
        key.str(), std::string {}, list->checksum, std::move(list->dependencies)};

    if (list->file.empty())
        return entry;

    entry.file = getPath(list->file);
    const auto result = examine(entry.file);

    if (!result || result->size != list->size)
        return std::nullopt;

    markAsUsed(listPath);
    markAsUsed(entry.file);

    return entry;
}

std::unique_ptr<llvm::MemoryBuffer> CompileCache::read(const Entry& entry) const
{
    auto buffer = llvm::MemoryBuffer::getFile(entry.file);

    if (buffer && getChecksum((*buffer)->getBuffer()) == entry.checksum)
        return std::move(*buffer);

    remove(entry.key);

    return nullptr;
}

std::optional<CompileCache::Entry>
    CompileCache::store(llvm::StringRef key,
                        llvm::StringRef extension,
                        llvm::StringRef content,
                        const Dependencies& dependencies) const
{
    const auto dependencyText = printDependencies(dependencies);

    if (!dependencyText)
        return std::nullopt;

    const auto listPath = getListPath(key);
    const auto previous = readList(listPath);
    auto entry =
        Entry {key.str(), std::string {}, getChecksum(content), dependencies};
    auto name = std::string {};

    // The name changes with the dependencies. Another process may just have read the
    // list of the previous result, and must not find this one in its place.
    if (!content.empty())
    {
        auto identity = CacheKey {};
        identity.add(*dependencyText);
        name = filePrefix + key.str() + '-' + identity.finish().substr(0, 16)
               + extension.str();
        entry.file = getPath(name);

        const auto existing = examine(entry.file);

        if ((!existing || existing->size != content.size())
            && !write(entry.file, content))
            return std::nullopt;
    }

    auto text = listHeader.str() + '\n' + std::to_string(content.size()) + ' '
                + std::to_string(entry.checksum) + ' ' + name + '\n'
                + *dependencyText;

    if (!write(listPath, text))
        return std::nullopt;

    if (previous && !previous->file.empty() && previous->file != name)
        fs::remove(getPath(previous->file));

    auto policy = llvm::CachePruningPolicy {};
    policy.MaxSizeBytes = maximumSize;
    llvm::consumeError(llvm::pruneCache(folder, policy).takeError());

    return entry;
}

void CompileCache::remove(llvm::StringRef key) const
{
    const auto listPath = getListPath(key);
    const auto list = readList(listPath);

    fs::remove(listPath);

    if (list && !list->file.empty())
        fs::remove(getPath(list->file));
}

std::string CompileCache::getPath(const std::string& name) const
{
    auto path = llvm::SmallString<256> {folder};
    llvm::sys::path::append(path, name);

    return std::string {path};
}

std::string CompileCache::getListPath(llvm::StringRef key) const
{
    return getPath(filePrefix + key.str() + ".txt");
}

// Under another name first, so that no process ever sees half a file.
bool CompileCache::write(llvm::StringRef path, llvm::StringRef content) const
{
    auto file = fs::TempFile::create(path + "-%%%%%%%%.tmp",
                                     fs::owner_read | fs::owner_write);

    if (!file)
    {
        llvm::consumeError(file.takeError());
        return false;
    }

    auto stream = llvm::raw_fd_ostream {file->FD, false};
    stream << content;
    stream.flush();

    if (stream.has_error())
    {
        stream.clear_error();
        llvm::consumeError(file->discard());
        return false;
    }

    if (auto error = file->keep(path))
    {
        llvm::consumeError(std::move(error));
        return false;
    }

    return true;
}
} // namespace EmbeddedCompiler::Toolchain
