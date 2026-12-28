#include "Workspace.h"

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <sstream>
#include <system_error>

using namespace nano;
using namespace eacp;

namespace
{
namespace fs = std::filesystem;

const auto threadSource =
    std::string {"#include <cmath>\n"
                 "#include <iostream>\n"
                 "#include <thread>\n"
                 "int main(int argc, char**)\n"
                 "{\n"
                 "    auto root = 0.0;\n"
                 "    auto thread = std::thread {[&] { root = std::sqrt(1763.0\n"
                 "        + argc); }};\n"
                 "    thread.join();\n"
                 "    std::cout << \"answer \" << root;\n"
                 "}\n"};

// stat() and atexit() are in glibc 2.28's libc_nonshared.a.
const auto cSource =
    std::string {"#include <pthread.h>\n"
                 "#include <stdio.h>\n"
                 "#include <stdlib.h>\n"
                 "#include <sys/stat.h>\n"
                 "static void leave(void) { puts(\"left\"); }\n"
                 "static void* run(void* text) { puts(text); return 0; }\n"
                 "int main(void)\n"
                 "{\n"
                 "    struct stat status;\n"
                 "    pthread_t thread;\n"
                 "    if (stat(\"main.c\", &status) != 0 || status.st_size == 0)\n"
                 "        return 1;\n"
                 "    if (atexit(leave) != 0)\n"
                 "        return 2;\n"
                 "    if (pthread_create(&thread, 0, run, \"ran\") != 0)\n"
                 "        return 3;\n"
                 "    return pthread_join(thread, 0);\n"
                 "}\n"};

fs::path appFolder()
{
    return fs::path {EMBEDDED_COMPILER_APP}.parent_path();
}

bool isInside(const std::string& path, const fs::path& folder)
{
    return fs::path {path}.lexically_normal().string().starts_with(
        folder.lexically_normal().string() + "/");
}

bool isRuntimeCLibrary(const std::string& path)
{
    auto name = fs::path {path}.filename().string();

    return name == "libc.so.6" || name == "libm.so.6" || name.starts_with("ld-");
}

// The absolute paths in the text. The programs run in the workspace, so whatever
// they find through a relative path is there.
Vector<std::string> absolutePaths(const std::string& text)
{
    auto paths = Vector<std::string> {};
    auto words = std::istringstream {text};

    for (auto word = std::string {}; words >> word;)
        if (word.starts_with('/'))
            paths.add(word);

    return paths;
}

// Builds a shared library with the app in the folder, and checks that nothing but
// that folder, the workspace and the machine's runtime C library is read.
void checkReadsOnlyShippedFiles(const Workspace& workspace, const fs::path& app)
{
    auto compiler = (app / fs::path {EMBEDDED_COMPILER_APP}.filename()).string();
    workspace.write("main.cpp", threadSource);

    auto headers = workspace.runProgram(compiler, {"c++", "-M", "main.cpp"});

    check(succeeded(headers));
    check(contains(headers.output, "/sysroot/usr/include/stdio.h"));

    for (const auto& path: absolutePaths(headers.output))
        check(isInside(path, app));

    auto linked = workspace.runProgram(
        compiler,
        {"c++", "-shared", "-Wl,--trace", "main.cpp", "-o", "libmain.so"});

    check(succeeded(linked));
    check(contains(linked.output, "/crti.o"));
    check(contains(linked.output, "/libc.so.6"));

    for (const auto& path: absolutePaths(linked.output))
        check(isInside(path, app) || isInside(path, workspace.folder.path().str())
              || isRuntimeCLibrary(path));
}

std::string outputOfProgram(const Workspace& workspace)
{
    auto ran = workspace.runProgram(workspace.path("program").str());
    check(succeeded(ran));

    return ran.output;
}

void checkBuilds(const Workspace& workspace, const Vector<std::string>& arguments)
{
    auto built = workspace.run(arguments);

    check(succeeded(built));
    check(built.errorOutput.empty());
}

void linkOrCopy(const fs::path& from, const fs::path& to)
{
    auto error = std::error_code {};
    fs::create_hard_link(from, to, error);

    if (error)
        fs::copy_file(from, to);
}
} // namespace

auto tOnlyShipped = test("Sysroot/onlyTheCLibraryComesFromTheMachine") = []
{
    auto workspace = Workspace {};
    checkReadsOnlyShippedFiles(workspace, appFolder());
};

auto tThreads = test("Sysroot/cppProgramWithThreadsRuns") = []
{
    auto workspace = Workspace {};
    workspace.write("main.cpp", threadSource);

    checkBuilds(workspace, {"c++", "main.cpp", "-o", "program"});
    check(outputOfProgram(workspace) == "answer 42");
};

auto tCThreads =test("Sysroot/cProgramUsingStatAtexitAndThreadsRuns") = []
{
    auto workspace = Workspace {};
    workspace.write("main.c", cSource);

    checkBuilds(workspace, {"cc", "main.c", "-o", "program"});
    check(outputOfProgram(workspace) == "ran\nleft\n");
};

auto tProtector = test("Sysroot/stackProtectorLinks") = []
{
    auto workspace = Workspace {};
    workspace.write("main.c", cSource);

    checkBuilds(workspace,
                {"cc", "-fstack-protector-all", "main.c", "-o", "program"});
    check(outputOfProgram(workspace) == "ran\nleft\n");
};

auto tLibraries = test("Sysroot/partsOfTheCLibraryCanBeNamed") = []
{
    auto workspace = Workspace {};
    workspace.write("main.c", cSource);

    checkBuilds(workspace,
                {"cc",
                 "-pthread",
                 "main.c",
                 "-lpthread",
                 "-ldl",
                 "-lrt",
                 "-lm",
                 "-lc",
                 "-o",
                 "program"});
    check(outputOfProgram(workspace) == "ran\nleft\n");
};

auto tInterpreter = test("Sysroot/programUsesTheStandardLoader") = []
{
    auto workspace = Workspace {};
    workspace.write("main.c", cSource);

    checkBuilds(workspace, {"cc", "main.c", "-o", "program"});

    auto headers =
        workspace.runProgram(READELF, {"--program-headers", "--wide", "program"});

    check(contains(headers.output, "interpreter: /lib"));
    check(!contains(headers.output, "sysroot"));
};

auto tUnshipped = test("Sysroot/unshippedLibrariesNameTheSystemOption") = []
{
    auto workspace = Workspace {};
    workspace.write("main.cpp", threadSource);

    for (const auto* option:
         {"-stdlib=libstdc++", "--rtlib=libgcc", "--unwindlib=libgcc", "-static"})
    {
        auto result = workspace.run({"c++", option, "main.cpp", "-o", "program"});

        check(failed(result));
        check(contains(result.errorOutput, option));
        check(contains(result.errorOutput, "'--system-toolchain'"));
        check(!Files::exists(workspace.path("program")));
    }
};

auto tOwnSysroot = test("Sysroot/anotherSysrootCanBeAskedFor") = []
{
    auto workspace = Workspace {};
    workspace.write("main.c", cSource);

    checkBuilds(workspace, {"cc", "--sysroot=/", "main.c", "-o", "program"});
    check(outputOfProgram(workspace) == "ran\nleft\n");

    auto headers = workspace.run({"cc", "--sysroot=/", "-M", "main.c"});

    check(succeeded(headers));
    check(!contains(headers.output, "/sysroot/"));
};

auto tMoved = test("Sysroot/copiedAppFolderStillWorks") = []
{
    auto workspace = Workspace {};
    auto app = fs::path {workspace.path("moved").str()};

    fs::create_directories(app);
    linkOrCopy(EMBEDDED_COMPILER_APP,
               app / fs::path {EMBEDDED_COMPILER_APP}.filename());

    for (const auto* folder: {"include", "lib", "sysroot"})
        fs::copy(appFolder() / folder,
                 app / folder,
                 fs::copy_options::recursive | fs::copy_options::copy_symlinks);

    checkReadsOnlyShippedFiles(workspace, app);
};
