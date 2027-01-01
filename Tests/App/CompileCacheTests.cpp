#include "Workspace.h"

#include <NanoTest/NanoTest.h>

#include <map>

using namespace nano;
using namespace eacp;

namespace
{
namespace fs = std::filesystem;

using Arguments = Vector<std::string>;
using CachedFiles = std::map<std::string, fs::file_time_type>;

const auto cacheOption = std::string {"--compile-cache=cache"};

#ifdef _WIN32
const auto libraryName = std::string {"answer.dll"};
#else
const auto libraryName = std::string {"libanswer.so"};
#endif

// Has an answer() that says which header and body it was compiled from.
std::string answerSource(const std::string& body)
{
    return "// A comment\n"
           "#include <vector>\n"
           "\n"
           "#include \"value.h\" // Another one\n"
           "\n"
           "EXPORTED int answer()\n"
           "{\n"
           "    return std::vector<int>{"
           + body + "}.front();\n}\n";
}

std::string valueHeader(const std::string& value)
{
    return "#ifdef _WIN32\n"
           "#define EXPORTED extern \"C\" __declspec(dllexport)\n"
           "#else\n"
           "#define EXPORTED extern \"C\"\n"
           "#endif\n"
           // No include guard: a second #include is an error.
           "struct Value { static constexpr int number = "
           + value + "; };\n";
}

// The files of a kind in the cache, and when each was written.
CachedFiles cachedFiles(const Workspace& workspace, const std::string& extension)
{
    auto files = CachedFiles {};
    auto error = std::error_code {};

    for (const auto& file:
         fs::directory_iterator {workspace.path("cache").str(), error})
        if (file.path().extension() == extension)
            files[file.path().filename().string()] = file.last_write_time();

    return files;
}

CachedFiles precompiledFiles(const Workspace& workspace)
{
    return cachedFiles(workspace, ".pch");
}

CachedFiles objectFiles(const Workspace& workspace)
{
    return cachedFiles(workspace, ".o");
}

// Keeps the size of the files.
void damage(const Workspace& workspace, const CachedFiles& files)
{
    for (const auto& [name, time]: files)
    {
        const auto path = workspace.path("cache/" + name);
        const auto size = Files::readFile(path).size();
        Files::writeFile(path, std::string(size, 'x'));
    }
}

// Changes a file without a sign of it, which only reading it again shows.
void writeUnnoticed(const Workspace& workspace,
                    const std::string& name,
                    const std::string& text)
{
    const auto path = fs::path {workspace.path(name).str()};
    const auto time = fs::last_write_time(path);
    workspace.write(name, text);
    fs::last_write_time(path, time);
}

Processes::ProcessResult compileObject(const Workspace& workspace,
                                       const Arguments& more = {})
{
    auto arguments =
        Arguments {"c++", cacheOption, "-c", "source.cpp", "-o", "source.o"};

    for (const auto& argument: more)
        arguments.push_back(argument);

    return workspace.run(arguments);
}

// Whether the source compiles without a message, and how many object files the cache
// has then.
void checkObjects(const Workspace& workspace,
                  std::size_t count,
                  const Arguments& more = {})
{
    fs::remove(workspace.path("source.o").str());
    const auto result = compileObject(workspace, more);

    check(succeeded(result));
    check(result.errorOutput.empty());
    check(workspace.hasObject("source.o"));
    check(objectFiles(workspace).size() == count);
}

// Without the time at which it was made, which those of Windows say.
std::string readObject(const Workspace& workspace, const std::string& name)
{
    auto object = Files::readFile(workspace.path(name));

#ifdef _WIN32
    constexpr auto timeOffset = 4;
    constexpr auto timeSize = 4;

    if (object.size() > timeOffset + timeSize)
        object.replace(timeOffset, timeSize, timeSize, '\0');
#endif

    return object;
}

// Compiles source.cpp without the cache, then twice with it.
void checkSameObject(const Workspace& workspace, const Arguments& more = {})
{
    auto plain = Arguments {"c++", "-c", "source.cpp", "-o", "plain.o"};

    for (const auto& argument: more)
        plain.push_back(argument);

    check(succeeded(workspace.run(plain)));
    const auto expected = readObject(workspace, "plain.o");

    for (auto run = 0; run < 2; ++run)
    {
        checkObjects(workspace, 1, more);
        check(readObject(workspace, "source.o") == expected);
    }
}

bool hasTemporaryFiles(const Workspace& workspace)
{
    for (const auto& file: fs::directory_iterator {workspace.path("cache").str()})
        if (file.path().extension() == ".tmp")
            return true;

    return false;
}

Arguments withCache(Arguments arguments)
{
    arguments.push_back(cacheOption);
    return arguments;
}

// Builds answer.cpp into a library of its own name, since a loaded one may stay in
// memory, and returns what it says.
int buildAnswer(const Workspace& workspace,
                const std::string& prefix,
                const Arguments& more = {})
{
    auto arguments = Arguments {
        "c++", cacheOption, "-shared", "answer.cpp", "-o", prefix + libraryName};

    for (const auto& argument: more)
        arguments.push_back(argument);

    auto result = workspace.run(arguments);

    check(succeeded(result));
    check(result.errorOutput.empty());

    return succeeded(result) ? callAnswer(workspace.path(prefix + libraryName)) : 0;
}

void checkSameMessages(const Workspace& workspace, const Arguments& arguments)
{
    const auto expected = workspace.run(arguments);
    check(!expected.errorOutput.empty());

    // The first may precompile, and the second finds what the first left.
    for (auto run = 0; run < 2; ++run)
    {
        const auto result = workspace.run(withCache(arguments));

        check(result.exitCode == expected.exitCode);
        check(result.output == expected.output);
        check(result.errorOutput == expected.errorOutput);
    }
}
} // namespace

auto tReused = test("CompileCache/secondCompileUsesTheFilesOfTheFirst") = []
{
    auto workspace = Workspace {};
    workspace.write("value.h", valueHeader("7"));
    workspace.write("answer.cpp", answerSource("Value::number"));

    check(buildAnswer(workspace, "first") == 7);
    const auto files = precompiledFiles(workspace);
    check(files.size() == 1);

    check(buildAnswer(workspace, "second") == 7);
    check(precompiledFiles(workspace) == files);
    check(!hasTemporaryFiles(workspace));
    check(workspace.temporariesAreGone());
};

auto tUsed = test("CompileCache/precompiledHeaderIsReallyUsed") = []
{
    auto workspace = Workspace {};
    workspace.write("value.h", valueHeader("7"));
    workspace.write("answer.cpp", answerSource("Value::number"));
    check(buildAnswer(workspace, "first") == 7);

    writeUnnoticed(workspace, "value.h", valueHeader("8"));
    workspace.write("answer.cpp", answerSource("Value::number + 10"));

    check(buildAnswer(workspace, "second") == 17);
};

auto tHeader = test("CompileCache/editedHeaderIsPickedUp") = []
{
    auto workspace = Workspace {};
    workspace.write("value.h", valueHeader("7"));
    workspace.write("answer.cpp", answerSource("Value::number"));
    check(buildAnswer(workspace, "first") == 7);
    const auto files = precompiledFiles(workspace);

    workspace.write("value.h", valueHeader("8"));
    check(buildAnswer(workspace, "second") == 8);

    // In place of the first, which nothing can use any more.
    check(precompiledFiles(workspace).size() == 1);
    check(precompiledFiles(workspace) != files);
};

auto tBody = test("CompileCache/editedBodyUsesTheSameFiles") = []
{
    auto workspace = Workspace {};
    workspace.write("value.h", valueHeader("7"));
    workspace.write("answer.cpp", answerSource("Value::number"));
    check(buildAnswer(workspace, "first") == 7);
    const auto files = precompiledFiles(workspace);

    workspace.write("answer.cpp",
                    "/* A longer comment\n   than before */\n"
                        + answerSource("Value::number + 1"));
    check(buildAnswer(workspace, "second") == 8);
    check(precompiledFiles(workspace) == files);
};

auto tOptions = test("CompileCache/otherOptionsGetOtherFiles") = []
{
    auto workspace = Workspace {};
    workspace.write("value.h", valueHeader("NUMBER"));
    workspace.write("answer.cpp", answerSource("Value::number"));

    check(buildAnswer(workspace, "first", {"-DNUMBER=1"}) == 1);
    check(precompiledFiles(workspace).size() == 1);
    check(buildAnswer(workspace, "second", {"-DNUMBER=2"}) == 2);
    check(precompiledFiles(workspace).size() == 2);
    check(buildAnswer(workspace, "third", {"-DNUMBER=2", "-O2"}) == 2);
    check(precompiledFiles(workspace).size() == 3);
    check(buildAnswer(workspace, "fourth", {"-DNUMBER=2", "-std=c++20"}) == 2);
    check(precompiledFiles(workspace).size() == 4);
};

auto tMessages = test("CompileCache/messagesAreTheSame") = []
{
    auto workspace = Workspace {};
    const auto start = std::string {"#include <vector>\n#include \"own.h\"\n"};
    workspace.write(
        "own.h",
        "#pragma once\n"
        "void take(int* pointer);\n"
        "#define BROKEN(x) take(x)\n"
        "template <typename T> void call(T value) { value.missing(); }\n");

    for (const auto* body:
         {"int broken = missing;\n",
          "void run() { int unused; }\n",
          "void run() { take(1); }\n",
          "void run() { BROKEN(1); }\n",
          "void run() { call(1); }\n",
          "void run() { std::vector<int> v; v.push_back(\"\"); }\n",
          "#include \"absent.h\"\n",
          "void run() { int* p = [] { return 1; }; }\n"})
    {
        workspace.write("source.cpp", start + body);

        const auto compile =
            Arguments {"c++", "-Wall", "-c", "source.cpp", "-o", "source.o"};
        checkSameMessages(workspace, compile);

        auto colored = compile;
        colored.push_back("-fcolor-diagnostics");
        checkSameMessages(workspace, colored);
    }

    check(precompiledFiles(workspace).size() == 1);
};

auto tHeaderMessages = test("CompileCache/messagesOfHeadersAreTheSame") = []
{
    auto workspace = Workspace {};
    const auto arguments =
        Arguments {"c++", "-Wall", "-c", "source.cpp", "-o", "source.o"};
    workspace.write("source.cpp", "#include \"own.h\"\nint value;\n");

    for (const auto* header: {"#warning From the header\n",
                              "int broken = missing;\n",
                              "#include \"absent.h\"\n",
                              "inline int nothing() {}\n"})
    {
        workspace.write("own.h", header);
        checkSameMessages(workspace, arguments);
    }

    workspace.write("absent.h", "");
    workspace.write("own.h", "#include \"absent.h\"\n");

    const auto result = workspace.run(withCache(arguments));
    check(succeeded(result));
    check(result.errorOutput.empty());
    check(workspace.hasObject("source.o"));
};

auto tIncompleteHeaders =
    test("CompileCache/headersThatOnlyWorkWithTheSourceStillCompile") = []
{
    auto workspace = Workspace {};
    workspace.write("open.h", "namespace Part {\n");
    workspace.write("source.cpp", "#include \"open.h\"\nint value;\n}\n");

    for (auto run = 0; run < 2; ++run)
    {
        const auto result = workspace.run(
            {"c++", cacheOption, "-c", "source.cpp", "-o", "source.o"});
        check(succeeded(result));
        check(result.errorOutput.empty());
    }

    check(workspace.hasObject("source.o"));
    check(precompiledFiles(workspace).empty());
};

auto tFolders = test("CompileCache/quotedIncludeIsTheOneBesideTheSource") = []
{
    auto workspace = Workspace {};

    for (const auto* folder: {"one", "two"})
        Files::createDirectories(workspace.path(folder));

    workspace.write("one/value.h", valueHeader("1"));
    workspace.write("two/value.h", valueHeader("2"));
    workspace.write("one/answer.cpp", answerSource("Value::number"));
    workspace.write("two/answer.cpp", answerSource("Value::number"));

    auto build = [&](const std::string& folder)
    {
        const auto output = folder + libraryName;
        const auto result = workspace.run(
            {"c++", cacheOption, "-shared", folder + "/answer.cpp", "-o", output});
        check(succeeded(result));

        return succeeded(result) ? callAnswer(workspace.path(output)) : 0;
    };

    check(build("one") == 1);
    check(build("two") == 2);
};

auto tSeveral = test("CompileCache/severalSourcesCompileAndLinkInOneCommand") = []
{
    auto workspace = Workspace {};
    workspace.write("value.h", valueHeader("7"));
    workspace.write("answer.cpp",
                    "#include \"value.h\"\n"
                    "#include <vector>\n"
                    "int other(const std::vector<int>& values);\n"
                    "EXPORTED int answer() { return other({Value::number, 2}); }\n");
    workspace.write("other.cpp",
                    "#include \"value.h\"\n"
                    "#include <vector>\n"
                    "int other(const std::vector<int>& values)\n"
                    "{\n"
                    "    return values[0] * 10 + values[1];\n"
                    "}\n");
    workspace.write("plain.cpp", "int plain;\n");
    workspace.write("arguments.txt",
                    cacheOption + " -shared answer.cpp other.cpp plain.cpp -o "
                        + libraryName);

    const auto result = workspace.run({"c++", "@arguments.txt"});

    check(succeeded(result));
    check(result.errorOutput.empty());
    check(callAnswer(workspace.path(libraryName)) == 72);
    check(precompiledFiles(workspace).size() == 1);
    check(workspace.temporariesAreGone());
};

auto tDamaged = test("CompileCache/damagedFileIsReplaced") = []
{
    auto workspace = Workspace {};
    workspace.write("value.h", valueHeader("7"));
    workspace.write("answer.cpp", answerSource("Value::number"));
    check(buildAnswer(workspace, "first") == 7);

    damage(workspace, precompiledFiles(workspace));

    for (const auto* body: {"Value::number + 1", "Value::number + 1 "})
    {
        workspace.write("answer.cpp", answerSource(body));
        check(buildAnswer(workspace, "second") == 8);
    }

    check(precompiledFiles(workspace).size() == 1);

    damage(workspace, objectFiles(workspace));
    check(buildAnswer(workspace, "third") == 8);

    for (const auto& [name, time]: objectFiles(workspace))
        fs::resize_file(workspace.path("cache/" + name).str(), 100);

    check(buildAnswer(workspace, "fourth") == 8);
};

auto tUnchanged = test("CompileCache/unchangedSourceIsNotCompiled") = []
{
    auto workspace = Workspace {};
    workspace.write("value.h", valueHeader("7"));
    workspace.write("answer.cpp", answerSource("Value::number"));
    check(buildAnswer(workspace, "first") == 7);
    const auto files = objectFiles(workspace);
    check(files.size() == 1);

    // Not even the precompiled header is needed.
    for (const auto& [name, time]: precompiledFiles(workspace))
        fs::remove(workspace.path("cache/" + name).str());

    writeUnnoticed(workspace, "value.h", valueHeader("8"));
    check(buildAnswer(workspace, "second") == 7);
    check(objectFiles(workspace) == files);
    check(precompiledFiles(workspace).empty());
    check(!hasTemporaryFiles(workspace));
    check(workspace.temporariesAreGone());
};

auto tSame = test("CompileCache/objectIsTheSameAsWithout") = []
{
    auto workspace = Workspace {};
    workspace.write("source.cpp",
                    "#include <vector>\n"
                    "#include <string>\n"
                    "std::vector<std::string> value() { return {__FILE__}; }\n");

    checkSameObject(workspace);
    check(precompiledFiles(workspace).size() == 1);
};

#ifdef _WIN32
auto tSameStreams = test("CompileCache/objectWithManyHeadersIsTheSame") = []
{
    auto workspace = Workspace {};
    workspace.write(
        "source.cpp",
        "#include <algorithm>\n"
        "#include <any>\n"
        "#include <format>\n"
        "#include <functional>\n"
        "#include <future>\n"
        "#include <iostream>\n"
        "#include <map>\n"
        "#include <memory>\n"
        "#include <optional>\n"
        "#include <variant>\n"
        "int main()\n"
        "{\n"
        "    auto names = std::map<std::string, std::any> {};\n"
        "    names[\"one\"] = std::make_shared<int>(1);\n"
        "    auto size = std::async([&] { return names.size(); });\n"
        "    auto value = std::variant<int, std::string> {\"two\"};\n"
        "    auto print = std::function<void()> {[&] {\n"
        "        std::cout << std::format(\"{} {}\\n\", size.get(),\n"
        "                                 std::get<1>(value)); }};\n"
        "    try { print(); return std::any_cast<int>(names[\"one\"]); }\n"
        "    catch (std::bad_any_cast error)\n"
        "    { std::cout << error.what(); }\n"
        "}\n");

    const auto standard = std::string {"-std=c++20"};
    check(succeeded(
        workspace.run({"c++", standard, "-c", "source.cpp", "-o", "plain.o"})));
    checkObjects(workspace, 1, {standard});

    // Some inline functions are in another order, since clang reads them from the
    // precompiled header only when they are used.
    check(readObject(workspace, "source.o").size()
          == readObject(workspace, "plain.o").size());
    check(precompiledFiles(workspace).size() == 1);
};

auto tSameWindows = test("CompileCache/objectWithWindowsHeaderIsTheSame") = []
{
    auto workspace = Workspace {};
    workspace.write("source.cpp",
                    "#include <windows.h>\n"
                    "#include <stdexcept>\n"
                    "template <typename T> int size(T) { return sizeof(T); }\n"
                    "int use()\n"
                    "{\n"
                    "    try { throw std::runtime_error {\"\"}; }\n"
                    "    catch (std::exception error) {}\n"
                    "    return size(LARGE_INTEGER {}.u) + size(SYSTEMTIME {})\n"
                    "           + size(INPUT {});\n"
                    "}\n");

    checkSameObject(workspace);
    check(precompiledFiles(workspace).size() == 1);
};
#endif

// Clang leaves what these are called after out of a precompiled header.
auto tUnnamed = test("CompileCache/symbolsOfUnnamedTypesAreTheSame") = []
{
    auto workspace = Workspace {};
    workspace.write(
        "value.h",
        "template <typename T> int number(T) { static int n; return ++n; }\n"
        "static struct { int value; } variable;\n"
        "typedef struct { int value; } *Pointer;\n"
        "typedef enum { } *EnumPointer;\n"
        "struct Outer { struct { int value; } member; };\n"
        "template <typename T> struct Holder\n"
        "{\n"
        "    struct { T value; } member;\n"
        "    typedef struct { T value; } *Pointer;\n"
        "};\n"
        "inline int useInHeader()\n"
        "{ return number(variable) + number(Holder<int> {}.member); }\n");
    workspace.write("source.cpp",
                    "#include \"value.h\"\n"
                    "int use()\n"
                    "{\n"
                    "    return useInHeader() + number(variable)\n"
                    "           + number(Pointer {}) + number(EnumPointer {})\n"
                    "           + number(Outer {}.member)\n"
                    "           + number(Holder<char> {}.member)\n"
                    "           + number(Holder<int>::Pointer {});\n"
                    "}\n");

    checkSameObject(workspace);
    check(precompiledFiles(workspace).size() == 1);
};

auto tExceptions = test("CompileCache/exceptionsOfHeadersAreCopiedWhenCaught") = []
{
    auto workspace = Workspace {};
    workspace.write(
        "raise.h",
        "struct Base\n"
        "{\n"
        "    Base() = default;\n"
        "    Base(const Base& other) : copies(other.copies + 1) {}\n"
        "    int copies = 0;\n"
        "};\n"
        "template <typename T> struct Error : Base\n"
        "{\n"
        "    Error() : self(this) {}\n"
        "    Error(const Error& other, int more = 10)\n"
        "        : Base(other), self(this), extra(other.extra + more) {}\n"
        "    Error* self;\n"
        "    int extra = 0;\n"
        "};\n"
        "inline void raise() { throw Error<int> {}; }\n");
    workspace.write("value.h", valueHeader("7"));
    workspace.write("answer.cpp",
                    "#include \"raise.h\"\n"
                    "#include \"value.h\"\n"
                    "EXPORTED int answer()\n"
                    "{\n"
                    "    int result = 0;\n"
                    "    try { raise(); }\n"
                    "    catch (Error<int> error)\n"
                    "    {\n"
                    "        result = error.copies + error.extra\n"
                    "                 + (error.self == &error ? 100 : 0);\n"
                    "    }\n"
                    "    try { raise(); }\n"
                    "    catch (Base base) { result += 1000 * base.copies; }\n"
                    "    return result;\n"
                    "}\n");

    check(buildAnswer(workspace, "first") == 1111);
    check(precompiledFiles(workspace).size() == 1);
};

#ifdef _WIN32
auto tPragmas = test("CompileCache/pragmasOfHeadersStayInEffect") = []
{
    for (const auto* pragma: {"#pragma data_seg(\".own\")\n",
                              "#pragma const_seg(push, \".own\")\n",
                              "#pragma code_seg(\".own\")\n",
                              "#pragma init_seg(lib)\n",
                              "#pragma vtordisp(off)\n",
                              "#pragma optimize(\"\", off)\n",
                              "#pragma function(memset)\n",
                              "#pragma section(\".own\", read, write)\n"})
    {
        auto workspace = Workspace {};
        workspace.write("value.h", pragma);
        workspace.write(
            "source.cpp",
            "#include \"value.h\"\n"
            "extern \"C\" void* memset(void*, int, unsigned long long);\n"
            "struct Base { virtual ~Base() {} virtual void run() {} };\n"
            "struct Derived : virtual Base\n"
            "{ Derived() {} ~Derived() {} void run() override {} int own = 1; };\n"
            "int start();\n"
            "int data = 1;\n"
            "int dynamic = start();\n"
            "extern const int constant = 2;\n"
            "int use() { Derived value; value.run(); return sizeof(value); }\n"
            "void clear(char* text) { memset(text, 0, 8); }\n");

        checkSameObject(workspace, {"-O2"});
        check(precompiledFiles(workspace).empty());
    }
};
#endif

auto tNested = test("CompileCache/editedNestedHeaderIsPickedUp") = []
{
    auto workspace = Workspace {};
    workspace.write("nested.h", valueHeader("7"));
    workspace.write("value.h", "#include \"nested.h\"\n");

    // Once in the precompiled header, and once after it.
    for (const auto* start: {"", "#define AFTER\n"})
    {
        workspace.write("nested.h", valueHeader("7"));
        workspace.write("answer.cpp", start + answerSource("Value::number"));
        check(buildAnswer(workspace, "first" + std::to_string(*start)) == 7);

        workspace.write("nested.h", valueHeader("12"));
        check(buildAnswer(workspace, "second" + std::to_string(*start)) == 12);
    }
};

auto tObjectOptions = test("CompileCache/otherOptionsGetOtherObjects") = []
{
    auto workspace = Workspace {};
    workspace.write("source.cpp", "int value() { return VALUE; }\n");

    checkObjects(workspace, 1, {"-DVALUE=1"});
    checkObjects(workspace, 2, {"-DVALUE=2"});
    checkObjects(workspace, 3, {"-DVALUE=2", "-O2"});
    checkObjects(workspace, 4, {"-DVALUE=2", "-g"});
    checkObjects(workspace, 4, {"-DVALUE=1"});
};

auto tWarnings = test("CompileCache/warningsAreRepeated") = []
{
    auto workspace = Workspace {};
    workspace.write("source.cpp", "#include <vector>\nvoid run() { int unused; }\n");

    for (auto run = 0; run < 3; ++run)
    {
        const auto result = compileObject(workspace, {"-Wall"});
        check(succeeded(result));
        check(contains(result.errorOutput, "unused variable"));
    }

    check(objectFiles(workspace).empty());
};

auto tVolatile = test("CompileCache/whatCanChangeByItselfIsNotStored") = []
{
    auto workspace = Workspace {};
    workspace.write("data.txt", "1");
    workspace.write("time.h", "inline const char* text() { return __TIME__; }\n");

    for (const auto* source: {"const char* text = __DATE__;\n",
                              "#include <stddef.h>\nconst char* text = __TIME__;\n",
                              "#include \"time.h\"\nconst char* value = text();\n",
                              "const char* text = __TIMESTAMP__;\n",
                              "#define NOW __TIME__\nconst char* text = NOW;\n",
                              "__asm__(\".incbin \\\"data.txt\\\"\");\n"})
    {
        workspace.write("source.cpp", source);
        checkObjects(workspace, 0);
    }
};

auto tLookup = test("CompileCache/newFileThatWasLookedForIsPickedUp") = []
{
    auto workspace = Workspace {};
    const auto source =
        std::string {"#if __has_include(\"value.h\")\n"
                     "#include \"value.h\"\n"
                     "#else\n"
                     "struct Value { static const int number = 1; };\n"
                     "#endif\n"};
    workspace.write("lookup.h", source);

    for (const auto& start: {source, std::string {"#include \"lookup.h\"\n"}})
    {
        fs::remove(workspace.path("value.h").str());
        workspace.write("source.cpp",
                        start + "static_assert(Value::number == EXPECTED);\n");
        check(succeeded(compileObject(workspace, {"-DEXPECTED=1"})));

        workspace.write("value.h",
                        "struct Value { static const int number = 2; };\n");
        check(!succeeded(compileObject(workspace, {"-DEXPECTED=1"})));
        check(succeeded(compileObject(workspace, {"-DEXPECTED=2"})));
    }
};

auto tEmbedded = test("CompileCache/editedEmbeddedFileIsPickedUp") = []
{
    auto workspace = Workspace {};
    workspace.write("value.h", valueHeader("1"));
    workspace.write("answer.cpp",
                    "#include \"value.h\"\n"
                    "const unsigned char text[] = {\n"
                    "#embed \"data.txt\"\n"
                    "};\n"
                    "EXPORTED int answer() { return text[0]; }\n");

    for (const auto* text: {"A", "AB", "CD"})
    {
        workspace.write("data.txt", text);
        check(buildAnswer(workspace, text, {"-Wno-c23-extensions"}) == text[0]);
    }

    check(!objectFiles(workspace).empty());
};

auto tOneChanged = test("CompileCache/onlyTheChangedSourceIsCompiled") = []
{
    auto workspace = Workspace {};
    workspace.write("value.h", valueHeader("7"));
    workspace.write("answer.cpp",
                    "#include \"value.h\"\n"
                    "int other();\n"
                    "EXPORTED int answer() { return other() + Value::number; }\n");
    workspace.write("other.cpp", "int other() { return 10; }\n");

    check(buildAnswer(workspace, "first", {"other.cpp"}) == 17);
    const auto files = objectFiles(workspace);
    check(files.size() == 2);

    workspace.write("other.cpp", "int other() { return 20; }\n");
    check(buildAnswer(workspace, "second", {"other.cpp"}) == 27);

    const auto now = objectFiles(workspace);
    check(now.size() == 3);

    for (const auto& [name, time]: files)
        check(now.at(name) == time);
};

auto tOtherOutputs = test("CompileCache/jobsWithOtherOutputsAreNotCached") = []
{
    auto workspace = Workspace {};
    workspace.write("source.cpp", "int value;\n");

    checkObjects(workspace, 0, {"-MD"});
    checkObjects(workspace, 0, {"-save-temps"});
    checkObjects(workspace, 0, {"-ftime-trace"});
    checkObjects(workspace, 0, {"-fprofile-instr-generate", "-fcoverage-mapping"});
};

auto tDebug = test("CompileCache/debugInformationNamesTheWorkingFolder") = []
{
    auto workspace = Workspace {};
    const auto cache = "--compile-cache=" + workspace.path("cache").str();
    const auto source =
        std::string {"#include <vector>\n"
                     "int value() { return std::vector<int> {1}[0]; }\n"};
    auto compileIn = [&](const std::string& name, const Arguments& more)
    {
        auto folder = Workspace {};
        folder.write("main.cpp", source);
        auto arguments = Arguments {"c++", cache, "-c", "main.cpp", "-o", name};

        for (const auto& argument: more)
            arguments.push_back(argument);

        const auto result = folder.run(arguments);
        check(succeeded(result));
        check(result.errorOutput.empty());
        check(folder.hasObject(name));

        const auto object = Files::readFile(folder.path(name));
        const auto folderName = fs::path {folder.path("").str()}.parent_path();

        return contains(object, folderName.filename().string());
    };

    // As the editor window does: in a new folder each time, now with a program of the
    // same name.
    check(!compileIn("one.o", {}));
    const auto files = objectFiles(workspace);
    const auto precompiled = precompiledFiles(workspace);
    check(files.size() == 1);
    check(precompiled.size() == 1);

    check(!compileIn("two.o", {}));
    check(objectFiles(workspace) == files);
    check(precompiledFiles(workspace) == precompiled);

#ifndef _WIN32
    check(compileIn("one.o", {"-g"}));
    check(compileIn("two.o", {"-g"}));
    check(objectFiles(workspace).size() == 3);
#endif
};

auto tMovedBody = test("CompileCache/editedBodyInAnotherFolderUsesTheSameFiles") = []
{
    auto workspace = Workspace {};
    const auto cache = "--compile-cache=" + workspace.path("cache").str();

    for (auto value: {1, 2, 3})
    {
        auto folder = Workspace {};
        folder.write("answer.cpp",
                     "#include <vector>\n"
                     "#ifdef _WIN32\n"
                     "__declspec(dllexport)\n"
                     "#endif\n"
                     "extern \"C\" int answer() { return std::vector<int> {"
                         + std::to_string(value) + "}[0]; }\n");

        const auto result =
            folder.run({"c++", cache, "-shared", "answer.cpp", "-o", libraryName});
        check(succeeded(result));
        check(result.errorOutput.empty());
        check(callAnswer(folder.path(libraryName)) == value);
    }

    check(precompiledFiles(workspace).size() == 1);
    check(objectFiles(workspace).size() == 3);
};

auto tCrash = test("CompileCache/crashWhilePrecompilingIsNoError") = []
{
    auto workspace = Workspace {};
    workspace.write("value.h", valueHeader("7"));

    // Only the #includes of the source are there while they are precompiled.
    workspace.write("own.h",
                    "#pragma once\n"
                    "#include \"answer.cpp\"\n"
                    "#ifndef HAS_BODY\n"
                    "#pragma clang __debug crash\n"
                    "#endif\n");
    workspace.write("answer.cpp",
                    "#include \"own.h\"\n"
                    "#ifndef HAS_BODY\n"
                    "#define HAS_BODY\n"
                    "#include \"value.h\"\n"
                    "EXPORTED int answer() { return Value::number; }\n"
                    "#endif\n");

    check(buildAnswer(workspace, "first") == 7);
    check(precompiledFiles(workspace).empty());
    check(workspace.temporariesAreGone());

    // The crash is remembered until a header changes, and this process stores it.
    check(buildAnswer(workspace, "second") == 7);
    check(precompiledFiles(workspace).empty());
    check(cachedFiles(workspace, ".txt").size() == 1);

    workspace.write("own.h", "#pragma once\n");
    check(buildAnswer(workspace, "third") == 7);
    check(precompiledFiles(workspace).size() == 1);
};

auto tOwnCrash = test("CompileCache/crashOfTheSourceIsReported") = []
{
    auto workspace = Workspace {};
    workspace.write("source.cpp",
                    "#include <vector>\n#pragma clang __debug crash\nint value;\n");

    const auto result = compileObject(workspace);
    check(!succeeded(result));
    check(!result.errorOutput.empty());
    check(!workspace.hasObject("source.o"));

    workspace.write("source.cpp", "#include <vector>\nint value;\n");
    checkObjects(workspace, 1);
};

auto tUnusable = test("CompileCache/unusableFolderIsNoError") = []
{
    auto workspace = Workspace {};
    workspace.write("value.h", valueHeader("7"));
    workspace.write("answer.cpp", answerSource("Value::number"));
    workspace.write("cache", "A file, not a folder");

    check(buildAnswer(workspace, "first") == 7);

#ifndef _WIN32
    fs::remove(workspace.path("cache").str());
    fs::create_directory(workspace.path("cache").str());
    fs::permissions(workspace.path("cache").str(),
                    fs::perms::owner_read | fs::perms::owner_exec);

    check(buildAnswer(workspace, "second") == 7);
    check(precompiledFiles(workspace).empty());

    fs::permissions(workspace.path("cache").str(), fs::perms::owner_all);
#endif
};

#ifndef _WIN32
auto tPrivate = test("CompileCache/folderIsOnlyForTheUser") = []
{
    auto workspace = Workspace {};
    workspace.write("value.h", valueHeader("7"));
    workspace.write("answer.cpp", answerSource("Value::number"));
    check(buildAnswer(workspace, "first") == 7);

    const auto path = fs::path {workspace.path("cache").str()};
    check(fs::status(path).permissions() == fs::perms::owner_all);

    // What is in a folder that others can write to cannot be trusted.
    const auto files = precompiledFiles(workspace);
    fs::permissions(path, fs::perms::all);
    workspace.write("value.h", valueHeader("8"));

    check(buildAnswer(workspace, "second") == 8);
    check(precompiledFiles(workspace) == files);
};
#endif

auto tOthers = test("CompileCache/otherJobsWorkAsBefore") = []
{
    auto workspace = Workspace {};
    workspace.write("main.c", "#include <stddef.h>\nint value(size_t new);\n");
    workspace.write("source.cpp", "#include <vector>\nint value;\n");

    check(succeeded(workspace.run({"cc", cacheOption, "-c", "main.c"})));
    check(workspace.hasObject("main.o"));

    const auto preprocessed =
        workspace.run({"c++", cacheOption, "-E", "source.cpp", "-o", "source.ii"});
    check(succeeded(preprocessed));

    check(succeeded(workspace.run({"c++", cacheOption, "-c", "source.ii"})));
    check(workspace.hasObject("source.o"));

    check(succeeded(workspace.run(
        {"c++", cacheOption, "-MD", "-c", "source.cpp", "-o", "d.o"})));
    check(contains(Files::readFile(workspace.path("d.d")), "vector"));

    check(precompiledFiles(workspace).empty());
};
