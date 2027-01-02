#pragma once

#include "FolderAccess.h"
#include "ProjectStore.h"

namespace WebDirectoryDemo
{
// A folder on the user's computer, or a copy of one. Saving writes only what changed, and
// no file that others changed since it was read.
class FolderStore final : public ProjectStore
{
public:
    // The second argument is Kind::folder or Kind::copy. Closes the folder in the end.
    FolderStore(const FolderContent& contentToUse, Kind kindToUse);
    ~FolderStore() override;

    FolderStore(const FolderStore&) = delete;
    FolderStore& operator=(const FolderStore&) = delete;

    Kind getKind() const override;
    Place getPlace() const override;
    void load(const std::function<void(const StoreContent&)>& onLoaded) override;
    void save(const Project& project,
              const std::function<void(const SaveResult&)>& onSaved) override;
    void watch(const std::function<void(const StoreContent&)>& onChanged) override;

    // The list would not have a file of another kind.
    std::string checkNewFile(const std::string& path) const override;

private:
    FolderContent content;
    Kind kind;
};
} // namespace WebDirectoryDemo
