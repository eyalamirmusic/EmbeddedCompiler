// Runs WebViewHost.js for the page around this frame, which has to have the same origin.
// A frame shows one View; for another one, load it again.
//
// It sends {source: 'WebViewHost', type, text}, where type is
// - ready: send {type: 'load', module}, the side module's ArrayBuffer, now.
// - shown: the View is in the window.
// - error: text says what failed, before shown or after it. Only save can follow an error.
// - save: Ctrl+S or Command+S was pressed in this frame, whose keys the other page does
//   not get.
//
// WebViewHost.html?module=<address of a side module>, of the same origin, shows it without
// another page.
{
    let hasFailed = false;
    let isLoading = false;

    const send = (type, text = '') =>
        parent.postMessage({source: 'WebViewHost', type, text}, location.origin);

    const report = (type, text = '') =>
    {
        if (hasFailed)
            return;

        hasFailed = type === 'error';
        (hasFailed ? console.error : console.log)(`view: ${type} ${text}`.trim());

        if (parent !== window)
            send(type, text);
    };

    if (parent !== window)
        onSaveShortcut(() => send('save'));

    const describe = error =>
    {
        // The module's exports are there only after it has started.
        if (error instanceof WebAssembly.Exception && Module.getExceptionMessage)
        {
            try
            {
                return `uncaught exception: ${Module.getExceptionMessage(error).join(': ')}`;
            }
            catch
            {
                return 'uncaught exception';
            }
        }

        const text = error?.message ?? String(error);

        // Emscripten's words for it. LoadView.js refuses nearly all such views before.
        return text.includes('resolved is not a function')
            ? 'the view called a function that the page does not have'
            : text;
    };

    const fail = error => report('error', describe(error));

    const load = async bytes =>
    {
        if (isLoading)
            return;

        isLoading = true;

        try
        {
            await Module.loadView(bytes);
        }
        catch (error)
        {
            report('error', `the view did not load: ${describe(error)}`);
        }
    };

    const loadFrom = async address =>
    {
        if (new URL(address, location.href).origin !== location.origin)
            throw new Error('the view has another origin');

        const response = await fetch(address);

        if (!response.ok)
            throw new Error(`${response.url}: ${response.status} ${response.statusText}`);

        await load(await response.arrayBuffer());
    };

    const address = new URLSearchParams(location.search).get('module');

    addEventListener('error', ({error, message}) =>
    {
        // The browser says so when a view gets a new size twice in a frame, and goes on.
        if (error || !message.startsWith('ResizeObserver loop'))
            fail(error ?? message);
    });
    addEventListener('unhandledrejection', event => fail(event.reason));

    globalThis.Module = {
        canvas: document.getElementById('canvas'),
        onAbort: fail,
        onRuntimeInitialized()
        {
            // eacp has asked for the device by now.
            if (!Module.preinitializedWebGPUDevice)
                fail('this browser provides no WebGPU device');
        },
        onViewState(type, text)
        {
            report(type, text);

            if (type !== 'ready' || hasFailed)
                return;

            addEventListener('message', ({data, origin, source}) =>
            {
                if (origin === location.origin && source === parent && data?.type === 'load')
                    load(data.module);
            });

            if (address)
                loadFrom(address).catch(fail);
        },
    };

    const script = document.createElement('script');
    script.src = 'WebViewHost.js';
    script.onerror = () => fail('WebViewHost.js did not load');
    document.body.append(script);
}
