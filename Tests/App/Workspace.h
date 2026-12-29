#pragma once

#include <eacp/Core/Plugins/DynamicLibrary.h>
#include <eacp/Core/Process/Process.h>
#include <eacp/Core/Utils/Files.h>
#include <eacp/Core/Utils/TemporaryFile.h>

#include <filesystem>
#include <string>

struct Workspace
{
    Workspace()
    {
        eacp::Files::createDirectories(folder.path());
        eacp::Files::createDirectories(path(temporaryName));
    }

    eacp::FilePath path(const std::string& name) const
    {
        return folder.path() / name;
    }

    void write(const std::string& name, const std::string& text) const
    {
        eacp::Files::writeFile(path(name), text);
    }

    eacp::Processes::ProcessResult
        run(const eacp::Vector<std::string>& arguments) const
    {
        return runProgram(EMBEDDED_COMPILER_APP, arguments);
    }

    eacp::Processes::ProcessResult
        runProgram(const std::string& executable,
                   const eacp::Vector<std::string>& arguments = {}) const
    {
        auto options = eacp::Processes::ProcessOptions {};
        options.executable = executable;
        options.arguments = arguments;
        options.workingDirectory = folder.path().str();
#ifdef _WIN32
        options.environment = {{"TMP", path(temporaryName).str()},
                               {"TEMP", path(temporaryName).str()}};
#else
        options.environment = {{"TMPDIR", path(temporaryName).str()}};
#endif

        return eacp::Processes::run(options);
    }

    bool hasObject(const std::string& name) const
    {
#ifdef __APPLE__
        constexpr auto* magic = "\xCF\xFA\xED\xFE";
        constexpr auto typeOffset = std::size_t {12};
        constexpr auto relocatable = '\1';
#elif defined(_WIN32)
        // The machine type of x64, and the size of the header only images have.
        constexpr auto* magic = "\x64\x86";
        constexpr auto typeOffset = std::size_t {16};
        constexpr auto relocatable = '\0';
#else
        constexpr auto* magic = "\177ELF";
        constexpr auto typeOffset = std::size_t {16};
        constexpr auto relocatable = '\1';
#endif

        if (!eacp::Files::isFile(path(name)))
            return false;

        auto bytes = eacp::Files::readFile(path(name));

        return bytes.size() > typeOffset && bytes.starts_with(magic)
               && bytes[typeOffset] == relocatable;
    }

    // Whether the programs run here removed their temporary files.
    bool temporariesAreGone() const
    {
        return std::filesystem::is_empty(path(temporaryName).str());
    }

    static constexpr auto temporaryName = "temporary";

    eacp::TemporaryFile folder;
};

// The folder of the files that ship with the app.
inline std::filesystem::path getDataFolder()
{
    auto folder = std::filesystem::path {EMBEDDED_COMPILER_APP}.parent_path();

#ifdef __APPLE__
    return folder.parent_path() / "Resources";
#else
    return folder;
#endif
}

inline bool contains(const std::string& text, const std::string& part)
{
    return text.find(part) != std::string::npos;
}

// Loads a shared library and returns what its answer() does, or 0 without one.
inline int callAnswer(const eacp::FilePath& path)
{
    auto library = eacp::Plugins::DynamicLibrary {path};
    auto answer = library.findFunction<int (*)()>("answer");

    return answer == nullptr ? 0 : answer();
}

inline bool succeeded(const eacp::Processes::ProcessResult& result)
{
    return result.exited && result.exitCode == 0;
}

inline bool failed(const eacp::Processes::ProcessResult& result)
{
    return result.exited && result.exitCode != 0;
}
