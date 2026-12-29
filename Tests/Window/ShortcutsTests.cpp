#include "Keys.h"

#include <EmbeddedCompiler/Window/Shortcuts.h>

#include <NanoTest/NanoTest.h>

using namespace nano;
using namespace EmbeddedCompiler;

namespace KeyCode = eacp::Graphics::KeyCode;

auto tCommands = test("Shortcuts/eachKeyHasItsCommand") = []
{
    check(getCommand(Keys::shortcut(KeyCode::B)) == Command::build);
    check(getCommand(Keys::shortcut(KeyCode::Return)) == Command::build);
    check(getCommand(Keys::shortcut(KeyCode::S)) == Command::save);
    check(getCommand(Keys::shortcut(KeyCode::X)) == Command::cut);
    check(getCommand(Keys::shortcut(KeyCode::C)) == Command::copy);
    check(getCommand(Keys::shortcut(KeyCode::V)) == Command::paste);
    check(getCommand(Keys::shortcut(KeyCode::A)) == Command::selectAll);
    check(getCommand(Keys::shortcut(KeyCode::Z)) == Command::undo);
    check(getCommand(Keys::shortcut(KeyCode::Y)) == Command::redo);
    check(getCommand(Keys::shiftShortcut(KeyCode::Z)) == Command::redo);
};

auto tOther = test("Shortcuts/otherKeysHaveNone") = []
{
    check(getCommand(Keys::plain(KeyCode::B, "b")) == Command::none);
    check(getCommand(Keys::plain(KeyCode::Return)) == Command::none);
    check(getCommand(Keys::shortcut(KeyCode::Q)) == Command::none);
    check(getCommand(Keys::shiftShortcut(KeyCode::C)) == Command::none);
};

auto tAltGr = test("Shortcuts/altGrTypesInsteadOfCutting") = []
{
    auto event = Keys::shortcut(KeyCode::X);
    event.modifiers.alt = true;

    check(getCommand(event) == Command::none);
};
