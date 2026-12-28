#pragma once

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
        options.environment = {{"TMPDIR", path(temporaryName).str()}};

        return eacp::Processes::run(options);
    }

    bool hasObject(const std::string& name) const
    {
        constexpr auto typeOffset = std::size_t {16};
        constexpr auto relocatable = '\1';

        if (!eacp::Files::isFile(path(name)))
            return false;

        auto bytes = eacp::Files::readFile(path(name));

        return bytes.size() > typeOffset && bytes.starts_with("\177ELF")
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

inline bool contains(const std::string& text, const std::string& part)
{
    return text.find(part) != std::string::npos;
}

inline bool succeeded(const eacp::Processes::ProcessResult& result)
{
    return result.exited && result.exitCode == 0;
}

inline bool failed(const eacp::Processes::ProcessResult& result)
{
    return result.exited && result.exitCode != 0;
}
