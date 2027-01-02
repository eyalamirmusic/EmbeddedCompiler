#include "FolderPanel.h"

namespace DirectoryDemo
{
using namespace eacp;

namespace
{
constexpr auto margin = 12.f;
constexpr auto buttonHeight = 28.f;
constexpr auto buttonGap = 8.f;
constexpr auto lineHeight = 32.f;
constexpr auto rowInset = 8.f;
} // namespace

FolderPanel::FolderPanel()
{
    folder.setThemeColour(UI::ThemeKeys::dimText);
    addChildren({create, open, folder, list});
    list.setModel(this);
}

void FolderPanel::show(const std::string& folderName,
                       const Vector<std::string>& fileNames)
{
    folder.setText(folderName);
    names = fileNames;
    list.updateContent();
}

void FolderPanel::select(int row)
{
    list.setSelectedRow(row);

    if (row >= 0)
        list.scrollToRow(row);
}

void FolderPanel::resized()
{
    auto area = getLocalBounds().inset(margin);

    auto buttons = area.removeFromTop(buttonHeight);

    if (open.isVisible())
    {
        open.setBounds(buttons.removeFromRight((buttons.w - buttonGap) / 2.f));
        buttons.removeFromRight(buttonGap);
    }

    create.setBounds(buttons);

    folder.setBounds(area.removeFromTop(lineHeight));
    list.setBounds(area);
}

void FolderPanel::paint(UI::Graphics& g)
{
    g.fillAll(getHostTheme().get(UI::ThemeKeys::background));
}

int FolderPanel::getNumRows()
{
    return names.size();
}

void FolderPanel::paintRow(UI::Graphics& g,
                           int row,
                           const UI::Rect& rowBounds,
                           bool selected)
{
    const auto& theme = getHostTheme();

    if (selected)
    {
        g.setColour(theme.get(UI::ThemeKeys::accentDim));
        g.fillRect(rowBounds);
    }

    g.setColour(theme.get(UI::ThemeKeys::text));
    g.drawText(names[row], rowBounds.inset(rowInset, 0.f));
}

void FolderPanel::selectedRowChanged(int row)
{
    onSelected(row);
}
} // namespace DirectoryDemo
