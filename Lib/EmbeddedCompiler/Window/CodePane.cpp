#include "CodePane.h"

#include <ECodeSyntax/SyntaxHighlighter.h>

#include <eacp/Core/App/Clipboard.h>

#include <utility>

namespace EmbeddedCompiler
{
using namespace eacp;

void CodePane::highlightCpp()
{
    auto cpp = makeOwned<ecode::SyntaxHighlighter>(
        ecode::SyntaxHighlighter::frameParseBudget);

    if (cpp->isValid())
        setHighlighter(OwningPointer<ecode::Highlighter> {std::move(cpp)});
}

void CodePane::keyDown(const Graphics::KeyEvent& event)
{
    const auto command = getCommand(event);
    const auto isForTheOwner = command == Command::build || command == Command::save;

    if (command != Command::none && !isForTheOwner)
    {
        run(command);
        return;
    }

    if (isForTheOwner || !editorWidget().keyDown(event))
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
