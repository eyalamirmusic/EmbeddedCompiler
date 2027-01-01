#pragma once

#include "Project.h"

#include <functional>
#include <optional>
#include <string>

namespace WebDirectoryDemo
{
struct StoreContent
{
    // Nothing when no project has been stored, or it cannot be read.
    std::optional<Files> files;

    // Why there is nothing to compile, or an empty text.
    std::string error;
};

struct SaveResult
{
    // What is stored now, of the files that were to be saved.
    Changes stored;

    // Those whose text in the store takes the place of the one in the project.
    Files restored;

    // Files that others changed since they were read. They were not saved, and the next
    // call overwrites them.
    eacp::Vector<std::string> conflicts;

    // About the other files. Can have two lines.
    std::string error;
};

// Where a project's files come from and are kept. All that it says is for people. The
// functions may call back before they return, or later, as a browser's files need. Nothing
// is called once the store is gone.
class ProjectStore
{
public:
    enum class Kind
    {
        // The one project that the browser keeps.
        browser,

        // A folder of the user's computer.
        folder,

        // The files of one, which cannot be saved: the changes are there to download.
        copy
    };

    struct Place
    {
        std::string text;
        bool isProblem = false;
    };

    virtual ~ProjectStore() = default;

    [[nodiscard]] virtual Kind getKind() const = 0;

    // A few words on where the files are.
    [[nodiscard]] virtual Place getPlace() const = 0;

    virtual void load(const std::function<void(const StoreContent&)>& onLoaded) = 0;

    // Stores the project's changes. Not called again before it has called back.
    virtual void save(const Project& project,
                      const std::function<void(const SaveResult&)>& onSaved) = 0;

    // Calls back with each later change that was not made by save().
    virtual void watch(const std::function<void(const StoreContent&)>&) {}

    // Why there can be no such file, or an empty text.
    [[nodiscard]] virtual std::string checkNewFile(const std::string&) const
    {
        return {};
    }
};
} // namespace WebDirectoryDemo
