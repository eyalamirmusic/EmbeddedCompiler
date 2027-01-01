// The mouse, the keyboard and the clipboard of a page in Chrome, which needs the
// permission for the last of them.

const modifiers = {none: 0, control: 2, command: 4, shift: 8};
const virtualKeys = {Backspace: 8, Enter: 13, End: 35, Home: 36, ArrowLeft: 37};

// Returns functions that use the Browser of the moment.
function createInput(getBrowser)
{
    const send = (method, parameters) => getBrowser().send(method, parameters);

    async function click({x, y})
    {
        const button = {x, y, button: 'left', clickCount: 1};
        await send('Input.dispatchMouseEvent', {type: 'mouseMoved', x, y});
        await send('Input.dispatchMouseEvent', {type: 'mousePressed', ...button});
        await send('Input.dispatchMouseEvent', {type: 'mouseReleased', ...button});
    }

    async function press(code, {held = modifiers.none, text} = {})
    {
        const key = text ?? code.replace(/^Key/, '').toLowerCase();
        const event = {
            code,
            key: text === '\r' ? 'Enter' : key,
            modifiers: held,
            windowsVirtualKeyCode: virtualKeys[code] ?? key.toUpperCase().charCodeAt(0),
        };

        await send('Input.dispatchKeyEvent', {type: 'keyDown', text, ...event});
        await send('Input.dispatchKeyEvent', {type: 'keyUp', ...event});
    }

    const pressWithControl = code => press(code, {held: modifiers.control});

    async function type(text)
    {
        for (const character of text)
            await press(`Key${character.toUpperCase()}`, {text: character});
    }

    const setClipboard = text =>
        getBrowser().evaluate(`navigator.clipboard.writeText(${JSON.stringify(text)})`);

    async function copy()
    {
        await setClipboard('nothing was copied');
        await pressWithControl('KeyC');
        return getBrowser().evaluate('navigator.clipboard.readText()');
    }

    async function copyAll()
    {
        await pressWithControl('KeyA');
        return copy();
    }

    return {click, press, pressWithControl, type, setClipboard, copy, copyAll};
}

module.exports = {createInput, modifiers};
