// Part of WebViewHost.js, where Emscripten's own names are in reach.
{
    // What a side module asks for and the page does not have. Emscripten would load it all
    // the same, and fail with "resolved is not a function" when one of them is called.
    const findMissingNames = module =>
    {
        const provided = new Set(WebAssembly.Module.exports(module).map(({name}) => name));
        const ownNames = ['__memory_base', '__table_base'];

        // An extern thread_local variable without a constructor leaves out its _ZTH.
        const isMissing = name => !ownNames.includes(name) && !provided.has(name)
                                  && !isSymbolDefined(name) && !name.startsWith('_ZTH');

        return [...new Set(WebAssembly.Module.imports(module).map(({name}) => name))]
            .filter(isMissing);
    };

    // Shows the View of a side module, given as its bytes. Everything after the checks here
    // is reported through Module.onViewState().
    Module['loadView'] = async bytes =>
    {
        const missing = findMissingNames(await WebAssembly.compile(bytes));

        if (missing.length > 0)
            throw new Error(`the page does not have ${missing.join(', ')}`);

        const path = '/View.wasm';
        FS.writeFile(path, new Uint8Array(bytes));

        const address = stringToNewUTF8(path);
        _showViewOfModule(address);
        _free(address);
    };
}
