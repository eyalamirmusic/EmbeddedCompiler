#include "CLibrary.h"

#include <algorithm>
#include <iterator>

#ifdef __linux__
#include <dlfcn.h>
#include <link.h>
#endif

namespace EmbeddedCompiler
{
namespace
{
#ifdef __linux__
// The dynamic loader resolves the name, as it did for this process, so no folder
// has to be guessed.
class LoadedLibrary
{
public:
    explicit LoadedLibrary(const char* name)
        : handle(::dlopen(name, RTLD_LAZY | RTLD_LOCAL))
    {
    }

    ~LoadedLibrary()
    {
        if (handle != nullptr)
            ::dlclose(handle);
    }

    LoadedLibrary(const LoadedLibrary&) = delete;
    LoadedLibrary& operator=(const LoadedLibrary&) = delete;

    std::string getPath() const
    {
        link_map* map = nullptr;

        if (handle == nullptr || ::dlinfo(handle, RTLD_DI_LINKMAP, &map) != 0)
            return {};

        return map->l_name;
    }

    bool has(const char* symbol) const
    {
        return handle != nullptr && ::dlsym(handle, symbol) != nullptr;
    }

private:
    void* handle;
};

// The loader's file name differs per architecture, but it always defines this.
std::string findLoader()
{
    auto info = Dl_info {};
    const auto* symbol = ::dlsym(RTLD_DEFAULT, "_r_debug");

    if (symbol == nullptr || ::dladdr(symbol, &info) == 0)
        return {};

    return info.dli_fname;
}
#endif

void addAsNeeded(std::vector<std::string>& arguments,
                 const std::vector<std::string>& paths)
{
    arguments.insert(arguments.end(), {"--push-state", "--as-needed"});
    std::ranges::copy_if(paths,
                         std::back_inserter(arguments),
                         [](const auto& path) { return !path.empty(); });
    arguments.emplace_back("--pop-state");
}

std::string findPart(const CLibrary& library, const std::string& name)
{
    auto found = std::ranges::find(
        library.separateParts, name, &CLibrary::Part::name);

    return found == library.separateParts.end() ? std::string {} : found->path;
}
} // namespace

CLibrary findRunningCLibrary()
{
    auto library = CLibrary {};

#ifdef __linux__
    auto libc = LoadedLibrary {"libc.so.6"};

    library.libc = libc.getPath();
    library.libm = LoadedLibrary {"libm.so.6"}.getPath();
    library.loader = findLoader();

    if (!libc.has("pthread_create"))
        library.separateParts = {
            {"pthread", LoadedLibrary {"libpthread.so.0"}.getPath()},
            {"dl", LoadedLibrary {"libdl.so.2"}.getPath()},
            {"rt", LoadedLibrary {"librt.so.1"}.getPath()}};
#endif

    return library;
}

std::vector<std::string> resolveLinkerArgument(const CLibrary& library,
                                               const std::string& argument)
{
    if (argument == "-lc" && !library.libc.empty())
    {
        // libc.so.6 comes first so that its own functions win over the static
        // ones. libpthread is there for the threads of libc++, which newer
        // versions find in libc.
        auto arguments = std::vector<std::string> {library.libc, "-lc_nonshared"};
        addAsNeeded(arguments, {library.loader, findPart(library, "pthread")});

        return arguments;
    }

    if (argument == "-lm" && !library.libm.empty())
        return {library.libm};

    for (const auto* name: {"pthread", "dl", "rt"})
    {
        if (argument != std::string {"-l"} + name)
            continue;

        auto path = findPart(library, name);

        if (path.empty())
            return {};

        return {path};
    }

    return {argument};
}
} // namespace EmbeddedCompiler
