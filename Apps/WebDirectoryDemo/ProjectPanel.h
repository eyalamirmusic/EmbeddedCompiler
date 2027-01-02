#pragma once

#include "ProjectStore.h"

#include <DirectoryDemo/FolderPanel.h>

#include <functional>
#include <string>

namespace WebDirectoryDemo
{
// The list of Apps/DirectoryDemo with its buttons, one more above them, and below the list
// what adds and deletes a file.
struct ProjectPanel final : eacp::UI::Component
{
    ProjectPanel();

    // The buttons for it: the first of the list starts the browser's project again, or goes
    // back to it. The one above is for a new folder where there can be one, and for a copy
    // downloads the changes.
    void showKind(ProjectStore::Kind kind, bool canMakeFolders);

    void showPlace(const ProjectStore::Place& place);

    // Of two lines at most. An empty text removes it.
    void showProblem(const std::string& text);

    void resized() override;
    void paint(eacp::UI::Graphics& g) override;

    // With the text of the name field.
    std::function<void(const std::string& path)> onAdd = [](const auto&) {};

    eacp::UI::Button extra;
    DirectoryDemo::FolderPanel files;
    eacp::UI::TextEditor name;
    eacp::UI::Button add {"Add File"};
    eacp::UI::Button remove {"Delete File..."};
    eacp::UI::Label problem;
    eacp::UI::Label advice;
};
} // namespace WebDirectoryDemo
