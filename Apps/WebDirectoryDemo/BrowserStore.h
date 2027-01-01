#pragma once

#include "ProjectStore.h"

namespace WebDirectoryDemo
{
// Keeps one project in the browser's localStorage, as a whole. It is not in eacp's app data
// directory: each page of the site writes back its own copy of that when it is hidden, and
// so a second tab would undo what was saved in the first.
class BrowserStore final : public ProjectStore
{
public:
    Kind getKind() const override;
    Place getPlace() const override;
    void load(const std::function<void(const StoreContent&)>& onLoaded) override;
    void save(const Project& project,
              const std::function<void(const SaveResult&)>& onSaved) override;

private:
    bool isKept = true;
};
} // namespace WebDirectoryDemo
