#include <EmbeddedCompiler/HotReload/SourceFolder.h>

#include <eacp/Core/Utils/Files.h>
#include <eacp/Core/Utils/StdPath.h>

#include <NanoTest/NanoTest.h>

#include <filesystem>

using namespace nano;
using namespace eacp;
using namespace EmbeddedCompiler;

namespace
{
struct TestFolder
{
    TestFolder() { Files::createDirectories(path); }

    void add(const std::string& name) const { Files::writeFile(path / name, ""); }

    SourceFolder scan() const { return scanSourceFolder(path); }

    Vector<FilePath> paths(const Vector<std::string>& names) const
    {
        auto result = Vector<FilePath> {};

        for (const auto& name: names)
            result.push_back(path / name);

        return result;
    }

    TemporaryFile root;
    FilePath path = root.path() / "a folder";
};

bool isError(const SourceFolder& folder, const std::string& part)
{
    return folder.error.find(part) != std::string::npos && folder.sources.empty()
           && folder.headers.empty();
}
} // namespace

auto tKinds = test("SourceFolder/findsSourcesAndHeadersInOrder") = []
{
    auto folder = TestFolder {};

    for (const auto* name: {"z.cpp",
                            "b.cc",
                            "a.cxx",
                            "sub folder/deep/c.cpp",
                            "1.h",
                            "2.hh",
                            "3.hpp",
                            "4.hxx",
                            "5.inl",
                            "sub folder/6.ipp",
                            "main.c",
                            "CMakeLists.txt",
                            "README",
                            "cpp"})
        folder.add(name);

    // Named like a source, but no file.
    Files::createDirectories(folder.path / "folder.cpp");

    const auto scan = folder.scan();
    check(scan.error.empty());
    check(scan.path == folder.path);
    check(scan.sources
          == folder.paths({"a.cxx", "b.cc", "sub folder/deep/c.cpp", "z.cpp"}));
    check(scan.headers
          == folder.paths(
              {"1.h", "2.hh", "3.hpp", "4.hxx", "5.inl", "sub folder/6.ipp"}));
};

auto tSkipped = test("SourceFolder/skipsHiddenFilesAndBuildFolders") = []
{
    auto folder = TestFolder {};

    for (const auto* name: {"main.cpp",
                            ".hidden.cpp",
                            ".git/hook.cpp",
                            "build/CMakeCache.txt",
                            "build/generated.cpp",
                            "build/deps/library.cpp",
                            "CMakeFiles/CompilerId.cpp"})
        folder.add(name);

    check(folder.scan().sources == folder.paths({"main.cpp"}));

    // The folder itself is searched even when a project was configured in it.
    folder.add("CMakeCache.txt");
    check(folder.scan().sources == folder.paths({"main.cpp"}));
};

auto tCompare = test("SourceFolder/scansDifferWhenFilesComeOrGo") = []
{
    auto folder = TestFolder {};
    folder.add("main.cpp");

    const auto first = folder.scan();
    Files::writeFile(folder.path / "main.cpp", "int number;");
    check(folder.scan() == first);

    folder.add("other.h");
    check(folder.scan() != first);

    Files::removeFile(folder.path / "other.h");
    check(folder.scan() == first);
};

auto tErrors = test("SourceFolder/saysWhyAFolderCannotBeUsed") = []
{
    auto folder = TestFolder {};
    check(isError(folder.scan(), "no .cpp"));

    folder.add("only.h");
    check(isError(folder.scan(), "no .cpp"));

    check(isError(scanSourceFolder(folder.path / "absent"), "could not be read"));
    check(isError(scanSourceFolder(folder.path / "only.h"), "could not be read"));
    check(isError(scanSourceFolder({}), "could not be read"));
};

auto tLimit = test("SourceFolder/stopsAtTheLimit") = []
{
    auto folder = TestFolder {};

    for (auto index = 0; index < maxSourceFolderFiles; ++index)
        folder.add(std::to_string(index) + ".cpp");

    check(folder.scan().error.empty());
    check(folder.scan().sources.size() == maxSourceFolderFiles);

    folder.add("one more.h");
    check(isError(folder.scan(), "more than 500 C++ files"));
};

// Windows asks for a privilege to make links, and has other permissions.
#ifndef _WIN32
auto tLinks = test("SourceFolder/followsLinksToFilesOnly") = []
{
    auto folder = TestFolder {};
    folder.add("main.cpp");
    Files::writeFile(folder.root.path() / "elsewhere" / "other.cpp", "");

    const auto elsewhere = toStdPath(folder.root.path() / "elsewhere");
    std::filesystem::create_directory_symlink(elsewhere,
                                              toStdPath(folder.path / "linked"));
    std::filesystem::create_directory_symlink(toStdPath(folder.path),
                                              toStdPath(folder.path / "loop"));
    std::filesystem::create_symlink(elsewhere / "other.cpp",
                                    toStdPath(folder.path / "link.cpp"));
    std::filesystem::create_symlink(elsewhere / "absent.cpp",
                                    toStdPath(folder.path / "broken.cpp"));

    check(folder.scan().sources == folder.paths({"link.cpp", "main.cpp"}));
};

auto tUnreadable = test("SourceFolder/skipsWhatCannotBeRead") = []
{
    auto folder = TestFolder {};
    folder.add("main.cpp");
    folder.add("locked/other.cpp");

    const auto locked = toStdPath(folder.path / "locked");
    std::filesystem::permissions(locked, std::filesystem::perms::none);
    const auto scan = folder.scan();
    std::filesystem::permissions(locked, std::filesystem::perms::owner_all);

    check(scan.error.empty());
    check(scan.sources.contains(folder.path / "main.cpp"));
};
#endif

auto tSettings = test("SourceFolder/addsItsFilesToTheSettings") = []
{
    auto folder = TestFolder {};
    folder.add("main.cpp");
    folder.add("sub/other.cpp");
    folder.add("sub/other.h");

    const auto base = PluginSettings {
        .compiler = "compiler", .arguments = {"-O2"}, .watchedFiles = {"old.cpp"}};
    const auto settings = addSourceFolder(base, folder.scan());

    const auto expected =
        Vector<std::string> {"-O2",
                             "-I" + folder.path.str(),
                             (folder.path / "main.cpp").str(),
                             (folder.path / "sub/other.cpp").str()};

    check(settings.compiler == base.compiler);
    check(settings.arguments == expected);
    check(settings.watchedFiles
          == folder.paths({"main.cpp", "sub/other.cpp", "sub/other.h"}));
};
