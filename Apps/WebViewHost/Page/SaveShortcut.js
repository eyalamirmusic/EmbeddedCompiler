// Calls back for Ctrl+S and Command+S on this page, for which the browser then does not
// open its own dialog. All other keys stay as they are.
globalThis.onSaveShortcut = callback => addEventListener('keydown', event =>
{
    const {key, code, ctrlKey, metaKey, altKey, shiftKey} = event;

    // On a keyboard of other than Latin letters it is the key in the same place.
    const isS = key.toLowerCase() === 's' || (key > '\x7f' && code === 'KeyS');

    if (!isS || ctrlKey === metaKey || altKey || shiftKey)
        return;

    event.preventDefault();

    if (!event.repeat)
        callback(event);
});
