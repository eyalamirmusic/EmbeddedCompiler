#include "PluginFolder.h"

#include <DirectoryDemo/StarterFolder.h>

#include <filesystem>

using namespace nano;
using namespace eacp;
using namespace DirectoryDemo;

namespace
{
const auto sample = FilePath {DIRECTORY_DEMO_SAMPLE};

Vector<std::string> getNames(const FilePath& folder)
{
    auto options = Files::DirectoryOptions {};
    options.recursive = true;

    auto names = Vector<std::string> {};

    for (const auto& file: Files::listFiles(folder, options))
        names.push_back(file.relativeTo(folder).str());

    return names;
}

bool isSample(const FilePath& folder)
{
    const auto names = getNames(sample);

    if (names.empty() || getNames(folder) != names)
        return false;

    for (const auto& name: names)
        if (Files::readFile(folder / name) != Files::readFile(sample / name))
            return false;

    return true;
}

void setWritable(const FilePath& folder, bool isWritable)
{
    std::filesystem::permissions(folder.str(),
                                 std::filesystem::perms::owner_write,
                                 isWritable ? std::filesystem::perm_options::add
                                            : std::filesystem::perm_options::remove);
}
} // namespace

// Fails for a file of Sample that StarterFiles.cmake does not name.
auto tCopy = test("StarterFolder/hasTheFilesOfTheSample") = []
{
    const auto root = TemporaryFile {};
    const auto folder = root.path() / "not there" / "a view";

    check(writeStarter(folder).empty());
    check(isSample(folder));
};

auto tHidden = test("StarterFolder/hiddenFilesDoNotCount") = []
{
    const auto root = TemporaryFile {};
    Files::writeFile(root.path() / ".DS_Store", "finder");

    check(writeStarter(root.path()).empty());
    check(isSample(root.path()));
    check(Files::readFile(root.path() / ".DS_Store") == "finder");
};

auto tRefused = test("StarterFolder/filesAreNeverReplaced") = []
{
    const auto root = TemporaryFile {};
    const auto folder = root.path() / "mine";
    Files::writeFile(folder / "Flower.cpp", "mine");

    check(contains(writeStarter(folder), "\"mine\" already has files"));
    check(getNames(folder) == Vector<std::string> {"Flower.cpp"});
    check(Files::readFile(folder / "Flower.cpp") == "mine");

    // Nor is anything written through a link, or beside an empty folder.
    const auto linked = root.path() / "linked";
    Files::createDirectories(linked);
    std::filesystem::create_symlink((root.path() / "target").str(),
                                    (linked / "Flower.cpp").str());
    check(!writeStarter(linked).empty());
    check(!Files::exists(root.path() / "target"));

    Files::createDirectories(root.path() / "parent" / "child");
    check(!writeStarter(root.path() / "parent").empty());
    check(getNames(root.path() / "parent").empty());

    check(contains(writeStarter(folder / "Flower.cpp"), "is a file"));
    check(Files::readFile(folder / "Flower.cpp") == "mine");
};

auto tUnwritable = test("StarterFolder/failuresAreExplained") = []
{
    const auto root = TemporaryFile {};
    const auto locked = root.path() / "locked";
    Files::createDirectories(locked);
    setWritable(locked, false);

    check(contains(writeStarter(locked), "\"locked\" could not be written"));
    check(contains(writeStarter(locked / "new"), "\"new\" could not be made"));
    check(!writeStarter({}).empty());

    setWritable(locked, true);
    check(getNames(locked).empty());
};

// The next launch would take the files that were written for the user's.
auto tPartial = test("StarterFolder/aFailureLeavesNoFiles") = []
{
    const auto root = TemporaryFile {};

    // So long that only the file in the subfolder has too long a path.
    constexpr auto length = std::size_t {1008};
    constexpr auto nameLength = std::size_t {200};
    auto path = root.path().str();

    while (path.size() + nameLength + 2 < length)
        path += "/" + std::string(nameLength, 'a');

    path += "/" + std::string(length - path.size() - 1, 'b');

    check(!writeStarter(path).empty());
    check(Files::isDirectory(path));
    check(Files::listDirectory(path).empty());
};

auto tFirst = test("StarterFolder/isWrittenOnlyWhenMissingOrEmpty") = []
{
    const auto root = TemporaryFile {};
    const auto starter = root.path() / "starter";

    const auto open = [&] { return getFirstFolder({"app"}, starter); };

    check(open().path == starter);
    check(isSample(starter));

    Files::writeFile(starter / "Flower.cpp", "mine");
    Files::removeFile(starter / "Palette.cpp");
    check(open().error.empty());
    check(Files::readFile(starter / "Flower.cpp") == "mine");
    check(!Files::exists(starter / "Palette.cpp"));

    Files::removeAll(starter);
    Files::createDirectories(starter);
    check(open().error.empty());
    check(isSample(starter));
};

auto tNamed = test("StarterFolder/aNamedFolderIsNotWrittenTo") = []
{
    const auto root = TemporaryFile {};
    const auto starter = root.path() / "starter";
    const auto named = root.path() / "named";
    Files::createDirectories(named);

    for (const auto& folder: {named, root.path() / "missing"})
    {
        const auto first = getFirstFolder({"app", folder.str()}, starter);
        check(first.path == folder);
        check(first.error.empty());
    }

    check(Files::listDirectory(named).empty());
    check(!Files::exists(root.path() / "missing"));
    check(!Files::exists(starter));
};

auto tPlace = test("StarterFolder/isInTheAppsData") = []
{
    const auto folder = getStarterFolder();
    check(folder
          == FilePath::appDataDirectory() / "EmbeddedCompiler" / "Directory Demo"
                 / "My View");
};
