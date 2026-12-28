#include "Workspace.h"

#include <NanoTest/NanoTest.h>

using namespace nano;
using namespace eacp;

namespace
{
struct SdkWorkspace : Workspace
{
    SdkWorkspace() { write("main.cpp", "int value;\n"); }

    std::string addDirectory(const std::string& name) const
    {
        Files::createDirectories(path(name));
        return path(name).str();
    }

    Processes::ProcessResult runWith(const std::string& developerDirectory,
                                     const std::string& sdkRoot,
                                     const Vector<std::string>& arguments) const
    {
        auto all = Vector<std::string> {"DEVELOPER_DIR=" + developerDirectory,
                                        "SDKROOT=" + sdkRoot,
                                        EMBEDDED_COMPILER_APP};

        for (const auto& argument: arguments)
            all.add(argument);

        return runProgram("/usr/bin/env", all);
    }

    // The planned compile job, with the options that come before -c.
    std::string plan(const std::string& developerDirectory,
                     const std::string& sdkRoot,
                     const Vector<std::string>& options = {}) const
    {
        auto arguments = Vector<std::string> {"c++", "-###"};

        for (const auto& option: options)
            arguments.add(option);

        arguments.add("-c");
        arguments.add("main.cpp");

        auto result = runWith(developerDirectory, sdkRoot, arguments);
        check(succeeded(result));

        return result.errorOutput;
    }

    // Hides the SDKs that are installed on the machine.
    Processes::ProcessResult
        runWithoutSdks(const Vector<std::string>& arguments) const
    {
        auto all = Vector<std::string> {"-p",
                                        "(version 1)(allow default)(deny file-read*"
                                        " (subpath \"/Library/Developer\")"
                                        " (regex #\"^/Applications/Xcode\"))",
                                        "/usr/bin/env",
                                        "DEVELOPER_DIR=" + path("missing").str(),
                                        "SDKROOT=",
                                        EMBEDDED_COMPILER_APP};

        for (const auto& argument: arguments)
            all.add(argument);

        return runProgram("/usr/bin/sandbox-exec", all);
    }
};

bool usesSdk(const std::string& plan, const std::string& sdk)
{
    return contains(plan, "\"-isysroot\" \"" + sdk + "\"");
}

struct DeveloperTools
{
    std::string directory;
    std::string sdk;
};

// The machine's Command Line Tools and Xcode, whichever it has.
Vector<DeveloperTools> getInstalledTools()
{
    const auto commandLineTools =
        std::string {"/Library/Developer/CommandLineTools"};
    const auto xcode = std::string {"/Applications/Xcode.app/Contents/Developer"};

    auto installed = Vector<DeveloperTools> {};

    for (const auto& tools:
         {DeveloperTools {commandLineTools, commandLineTools + "/SDKs/MacOSX.sdk"},
          DeveloperTools {
              xcode,
              xcode + "/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk"}})
        if (Files::exists(tools.sdk))
            installed.add(tools);

    check(!installed.empty());

    return installed;
}

bool linksWithSdk(const SdkWorkspace& workspace, const DeveloperTools& tools)
{
    const auto plan =
        workspace.runWith(tools.directory, "", {"c++", "-###", "main.cpp"});

    return contains(plan.errorOutput, "\"-syslibroot\" \"" + tools.sdk + "\"");
}
} // namespace

auto tDeveloperDirectory = test("AppleSdk/comesFromTheDeveloperDirectory") = []
{
    const auto xcodeSdk =
        std::string {"Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk"};

    for (const auto& location: {std::string {"SDKs/MacOSX.sdk"},
                                xcodeSdk,
                                "Contents/Developer/" + xcodeSdk})
    {
        auto workspace = SdkWorkspace {};
        const auto sdk = workspace.addDirectory("tools/" + location);

        check(usesSdk(workspace.plan(workspace.path("tools").str(), ""), sdk));
    }
};

auto tUserSdk = test("AppleSdk/ownIsysrootWins") = []
{
    auto workspace = SdkWorkspace {};
    const auto found = workspace.addDirectory("tools/SDKs/MacOSX.sdk");
    const auto fromEnvironment = workspace.addDirectory("environment.sdk");
    const auto own = workspace.addDirectory("own.sdk");

    const auto plan = workspace.plan(
        workspace.path("tools").str(), fromEnvironment, {"-isysroot", own});

    check(usesSdk(plan, own));
    check(!contains(plan, found));
    check(!contains(plan, fromEnvironment));
};

auto tUserSysroot = test("AppleSdk/ownSysrootWins") = []
{
    auto workspace = SdkWorkspace {};
    const auto found = workspace.addDirectory("tools/SDKs/MacOSX.sdk");
    const auto own = workspace.addDirectory("own.sdk");

    const auto plan =
        workspace.plan(workspace.path("tools").str(), "", {"--sysroot=" + own});

    check(usesSdk(plan, own));
    check(!contains(plan, found));
};

auto tSdkRoot = test("AppleSdk/sdkRootWinsOverTheDeveloperDirectory") = []
{
    auto workspace = SdkWorkspace {};
    const auto found = workspace.addDirectory("tools/SDKs/MacOSX.sdk");
    const auto fromEnvironment = workspace.addDirectory("environment.sdk");

    const auto plan = workspace.plan(workspace.path("tools").str(), fromEnvironment);

    check(usesSdk(plan, fromEnvironment));
    check(!contains(plan, found));
};

auto tUnusableSdkRoot = test("AppleSdk/unusableSdkRootIsIgnored") = []
{
    auto workspace = SdkWorkspace {};
    const auto found = workspace.addDirectory("tools/SDKs/MacOSX.sdk");
    workspace.addDirectory("relative.sdk");

    for (const auto& sdkRoot: {std::string {"/"},
                               std::string {"relative.sdk"},
                               workspace.path("missing.sdk").str()})
        check(
            usesSdk(workspace.plan(workspace.path("tools").str(), sdkRoot), found));
};

auto tOtherTarget = test("AppleSdk/isNotUsedForOtherSystems") = []
{
    auto workspace = SdkWorkspace {};
    const auto found = workspace.addDirectory("tools/SDKs/MacOSX.sdk");

    const auto plan = workspace.plan(
        workspace.path("tools").str(), "", {"--target=aarch64-linux-gnu"});

    check(!contains(plan, found));
};

auto tProgram = test("AppleSdk/programsLinkAndRunWithEachInstalledSdk") = []
{
    for (const auto& tools: getInstalledTools())
    {
        auto workspace = SdkWorkspace {};
        workspace.write("main.cpp",
                        "#include <iostream>\n"
                        "#include <stdexcept>\n"
                        "int main()\n"
                        "{\n"
                        "    try { throw std::runtime_error {\"thrown\"}; }\n"
                        "    catch (const std::exception& error)\n"
                        "    { std::cout << error.what(); }\n"
                        "    return 7;\n"
                        "}\n");

        check(linksWithSdk(workspace, tools));

        auto built = workspace.runWith(
            tools.directory, "", {"c++", "main.cpp", "-o", "program"});

        check(succeeded(built));
        check(built.errorOutput.empty());

        auto ran = workspace.runProgram(workspace.path("program").str());

        check(ran.exited);
        check(ran.exitCode == 7);
        check(ran.output == "thrown");
    }
};

auto tLibrary = test("AppleSdk/sharedLibrariesLoadWithEachInstalledSdk") = []
{
    for (const auto& tools: getInstalledTools())
    {
        auto workspace = SdkWorkspace {};
        workspace.write("main.cpp",
                        "#include <string>\n"
                        "extern \"C\" int answer() { return std::stoi(\"42\"); }\n");

        check(linksWithSdk(workspace, tools));

        auto built = workspace.runWith(
            tools.directory, "", {"c++", "-shared", "main.cpp", "-o", "main.so"});

        check(succeeded(built));
        check(built.errorOutput.empty());
        check(callAnswer(workspace.path("main.so")) == 42);
    }
};

auto tMissing = test("AppleSdk/missingSdkNamesTheCommandThatInstallsIt") = []
{
    auto workspace = SdkWorkspace {};

    auto result = workspace.runWithoutSdks({"c++", "-c", "main.cpp"});

    check(failed(result));
    check(result.errorOutput
          == "EmbeddedCompiler: error: no macOS SDK found; install Apple's Command "
             "Line Tools with 'xcode-select --install'\n");
    check(!Files::exists(workspace.path("main.o")));
};

auto tInformation = test("AppleSdk/versionAndHelpNeedNoSdk") = []
{
    auto workspace = SdkWorkspace {};

    for (const auto& arguments: {Vector<std::string> {"--version"},
                                 Vector<std::string> {"--help"},
                                 Vector<std::string> {"c++", "--version"},
                                 Vector<std::string> {"c++", "--help"}})
    {
        auto result = workspace.runWithoutSdks(arguments);

        check(succeeded(result));
        check(result.errorOutput.empty());
    }
};
