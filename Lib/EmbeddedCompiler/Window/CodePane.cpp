#include "CodePane.h"

#include <eacp/Core/App/Clipboard.h>

namespace EmbeddedCompiler
{
using namespace eacp;

void CodePane::keyDown(const Graphics::KeyEvent& event)
{
    const auto command = getCommand(event);

    if (command != Command::none && command != Command::build)
    {
        run(command);
        return;
    }

    if (command == Command::build || !editorWidget().keyDown(event))
        passKeyOn();
}

void CodePane::run(Command command)
{
    if (command == Command::copy || command == Command::cut)
    {
        const auto selected = editor().selectedText();

        if (selected.empty())
            return;

        Clipboard::copyText(selected);
    }

    if (command == Command::selectAll)
        editor().selectAll();

    if (!isReadOnly())
        runEdit(command);

    editorWidget().wake();
}

void CodePane::runEdit(Command command)
{
    if (command == Command::cut)
        editor().backspace();
    else if (command == Command::paste)
        paste();
    else if (command == Command::undo)
        editor().undo();
    else if (command == Command::redo)
        editor().redo();
}

void CodePane::paste()
{
    const auto text = Clipboard::getText();

    if (text.empty())
        return;

    editor().breakUndoStep();
    editor().insert(text);
    editor().breakUndoStep();
}

void CodePane::append(std::string_view text)
{
    editor().moveToDocumentEnd();
    editor().insert(text);
    editorWidget().wake();
}

void CodePane::clear()
{
    setText({});
    editorWidget().wake();
}
} // namespace EmbeddedCompiler
