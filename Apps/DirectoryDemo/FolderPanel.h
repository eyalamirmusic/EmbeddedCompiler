#pragma once

#include <eacp/UI/UI.h>

#include <functional>
#include <string>

namespace DirectoryDemo
{
// Buttons for a new and for another folder, the folder's name and a list of its files.
// Without the second button, which an owner can hide, the first has the room of both.
struct FolderPanel final
    : eacp::UI::Component
    , eacp::UI::ListBoxModel
{
    FolderPanel();

    void show(const std::string& folderName,
              const eacp::Vector<std::string>& fileNames);

    // -1 for none.
    void select(int row);

    void resized() override;
    void paint(eacp::UI::Graphics& g) override;

    int getNumRows() override;
    void paintRow(eacp::UI::Graphics& g,
                  int row,
                  const eacp::UI::Rect& rowBounds,
                  bool selected) override;
    void selectedRowChanged(int row) override;

    std::function<void(int row)> onSelected = [](int) {};

    eacp::UI::Button create {"New Folder..."};
    eacp::UI::Button open {"Open Folder..."};
    eacp::UI::Label folder;
    eacp::UI::ListBox list;
    eacp::Vector<std::string> names;
};
} // namespace DirectoryDemo
