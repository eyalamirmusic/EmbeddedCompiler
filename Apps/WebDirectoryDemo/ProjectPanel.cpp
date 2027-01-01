#include "ProjectPanel.h"

namespace WebDirectoryDemo
{
using namespace eacp;

namespace
{
constexpr auto margin = 12.f;
constexpr auto rowHeight = 28.f;
constexpr auto problemHeight = 18.f;
constexpr auto gap = 8.f;

const auto problemColour = UI::Color {0.95f, 0.75f, 0.40f};
} // namespace

ProjectPanel::ProjectPanel()
{
    name.setPlaceholder("Folder/NewFile.cpp");
    name.onReturnKey = [this](const auto& path) { onAdd(path); };
    name.onTextChange = [this](const auto&) { showProblem({}); };
    add.onClick = [this] { onAdd(name.getText()); };
    problem.setColour(problemColour);
    advice.setColour(problemColour);

    addChildren({extra, files, name, add, remove, problem, advice});
}

void ProjectPanel::showKind(ProjectStore::Kind kind, bool canMakeFolders)
{
    using Kind = ProjectStore::Kind;

    files.create.setText(kind == Kind::browser ? "New Project..."
                                               : "Browser Project");
    extra.setText(kind == Kind::copy ? "Download Changes" : "New Folder...");
    extra.setVisible(kind == Kind::copy || canMakeFolders);
    resized();
}

void ProjectPanel::showPlace(const ProjectStore::Place& place)
{
    files.folder.setText(place.text);

    if (place.isProblem)
        files.folder.setColour(problemColour);
    else
        files.folder.setThemeColour(UI::ThemeKeys::dimText);
}

void ProjectPanel::showProblem(const std::string& text)
{
    const auto end = text.find('\n');
    problem.setText(text.substr(0, end));
    advice.setText(end == std::string::npos ? "" : text.substr(end + 1));
}

void ProjectPanel::resized()
{
    auto area = getLocalBounds();
    auto form =
        area.removeFromBottom(margin + 2.f * (rowHeight + problemHeight) + gap);

    if (extra.isVisible())
        extra.setBounds(area.removeFromTop(margin + rowHeight)
                            .inset(margin, 0.f)
                            .removeFromBottom(rowHeight));

    files.setBounds(area);

    form.removeFromBottom(margin);
    form = form.inset(margin, 0.f);
    name.setBounds(form.removeFromTop(rowHeight));
    form.removeFromTop(gap);

    auto buttons = form.removeFromTop(rowHeight);
    add.setBounds(buttons.removeFromLeft((buttons.w - gap) / 2.f));
    buttons.removeFromLeft(gap);
    remove.setBounds(buttons);

    problem.setBounds(form.removeFromTop(problemHeight));
    advice.setBounds(form);
}

void ProjectPanel::paint(UI::Graphics& g)
{
    g.fillAll(getHostTheme().get(UI::ThemeKeys::background));
}
} // namespace WebDirectoryDemo
