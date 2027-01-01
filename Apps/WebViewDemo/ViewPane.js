// The element over the window that LiveView.js shows the View in. ViewPane.cpp calls these
// functions, and places the element where the window has room for it.
globalThis.viewPane = (() =>
{
    const element = document.createElement('div');
    let view = null;
    let report = null;

    // Calls wait for LiveView.js, in their order.
    const run = async action =>
    {
        try
        {
            action(await view);
        }
        catch (error)
        {
            report({type: 'loadError', text: `LiveView.js could not be used: ${error.message}. `
                                             + 'Reload the page.'});
        }
    };

    return {
        open({onState, onSave})
        {
            const canvas = document.getElementById('canvas');

            // The View's frame takes the mouse once it is seen. Until then what the window
            // has below it does.
            element.id = 'view';
            element.style = 'position: absolute; pointer-events: none';
            canvas.parentElement.append(element);

            report = onState;
            view = import('./LiveView.js').then(({LiveView}) =>
            {
                // The page shows the canvas by now, which has to come first.
                if (document.activeElement === document.body)
                    canvas.focus();

                return new LiveView(element, {onState, onSave});
            });

            // With the keyboard in the canvas the window gets the key itself.
            onSaveShortcut(({target}) =>
            {
                if (target !== canvas)
                    onSave();
            });
        },

        show: files => run(live => live.showFiles(files)),
        cancel: () => run(live => live.cancel()),

        // In CSS pixels, which are the window's points.
        setBounds(x, y, width, height)
        {
            Object.assign(element.style, {
                left: `${x}px`, top: `${y}px`, width: `${width}px`, height: `${height}px`});
        },
    };
})();
