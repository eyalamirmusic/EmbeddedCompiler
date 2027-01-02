#pragma once

#include <llvm/ADT/ArrayRef.h>
#include <llvm/ADT/StringRef.h>
#include <llvm/Support/Chrono.h>
#include <llvm/Support/MemoryBuffer.h>
#include <llvm/Support/SHA256.h>

#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace EmbeddedCompiler::Toolchain
{
// A file that a result was made from, as it was then.
struct Dependency
{
    // The size of a file that was looked for and not there.
    static constexpr auto absent = std::numeric_limits<std::uint64_t>::max();

    std::string path;
    std::uint64_t size = 0;
    std::int64_t time = 0;
};

using Dependencies = std::vector<Dependency>;

// Nothing if a file is missing or was changed since the time given, when what was read
// from it may not be what it holds now.
std::optional<Dependencies> examineDependencies(llvm::ArrayRef<std::string> paths,
                                                llvm::sys::TimePoint<> since);

// Names a result by all that decides what it is, except for the files that are its
// dependencies.
class CacheKey
{
public:
    void add(llvm::StringRef part);
    std::string finish();

private:
    llvm::SHA256 hash;
};

// The names that a result can have.
struct CacheKeys
{
    const std::string& choose(bool isPortable) const
    {
        return isPortable && !portable.empty() ? portable : local;
    }

    // For a result that is the same in every working folder. Empty if it cannot be.
    std::string portable;
    std::string local;
};

// A folder of results of earlier compile jobs, which several processes can use at the
// same time. Each key has a small text file with the dependencies and the name of the
// file with the result.
class CompileCache
{
public:
    struct Entry
    {
        std::string key;
        // Empty if it is known that this key has no usable result.
        std::string file;
        std::uint64_t checksum = 0;
        Dependencies dependencies;
    };

    // Creates the folder if needed. Nothing if it cannot be used.
    static std::optional<CompileCache> open(llvm::StringRef folder,
                                            llvm::StringRef executable);

    // Starts with what identifies this build of the compiler.
    CacheKey startKey() const;

    // Nothing if there is no entry or one of its dependencies has changed.
    std::optional<Entry> find(const CacheKeys& keys) const;

    // What is in the entry's file. Removes the entry and returns nothing if it is
    // damaged.
    std::unique_ptr<llvm::MemoryBuffer> read(const Entry& entry) const;

    // Empty content says that this key has no usable result. Returns nothing if the
    // entry could not be written.
    std::optional<Entry> store(llvm::StringRef key,
                               llvm::StringRef extension,
                               llvm::StringRef content,
                               const Dependencies& dependencies) const;

    void remove(llvm::StringRef key) const;

private:
    std::optional<Entry> find(llvm::StringRef key) const;
    std::string getPath(const std::string& name) const;
    std::string getListPath(llvm::StringRef key) const;
    bool write(llvm::StringRef path, llvm::StringRef content) const;

    std::string folder;
    std::string compiler;
};
} // namespace EmbeddedCompiler::Toolchain
