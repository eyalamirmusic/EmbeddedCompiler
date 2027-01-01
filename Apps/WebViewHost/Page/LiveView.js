// Compiles the source of an eacp View in workers, and shows the View in a frame:
//
//     const view = new LiveView(container, {onState: ({type, text}) => showState(type, text)});
//     view.show(source);
//     view.show(changedSource);
//
// The View that was shown last stays, and runs on, until the next one is in its window.

import {loadCompiler} from './Downloads.js';
import {getIncludes} from './Includes.js';
import {startWasmJob} from './WasmJob/WasmJob.js';

const updatedAdvice = 'The site may have been updated: copy your source and reload the page.';

// Given to a View that replaces another, to draw before it is seen. Frames do not come
// while the page is in the background.
const drawingTime = 250;

export class LiveView
{
    #container;
    #onState;
    #onSave;
    #files = null;
    #precompiled = null;
    #build = null;
    #shown = null;
    #isClosed = false;

    // The container is an element with a size. Its position should not be static, as the
    // frames fill it.
    //
    // onState({type, text}) is called with each of these types. All but the first two
    // and the last are the end of a show():
    // - downloading: also has loaded and total, in bytes. Only the first build does this.
    // - building: also when a View is starting.
    // - shown: text has the compiler's warnings.
    // - compileError: text is all that the compiler wrote.
    // - loadError: the View did not start, or the compiler could not be used.
    // - runtimeError: the View that was shown has failed. It stays, but no longer runs.
    //
    // onSave() is called for Ctrl+S and Command+S while the View has the keyboard.
    constructor(container, {onState = () => {}, onSave = () => {}} = {})
    {
        this.#container = container;
        this.#onState = onState;
        this.#onSave = onSave;
        addEventListener('message', this.#receive);
    }

    // Takes the place of a show() that has not ended, which then reports nothing more.
    async show(source)
    {
        if (this.#isClosed)
            return;

        this.#dropBuild();

        const build = {job: null, frame: null, module: null, output: ''};
        this.#build = build;

        try
        {
            const files = await this.#getFiles(build);

            if (this.#build !== build)
                return;

            this.#report(build, 'building');
            const module = await this.#compile(build, files, source);

            if (module && this.#build === build)
                this.#open(build, module);
        }
        catch (error)
        {
            this.#end(build, 'loadError', String(error?.message ?? error));
        }
    }

    // Ends a show() that has not ended, which then reports nothing more. The View that was
    // shown last stays. What the next builds can use goes on: the download and the headers.
    cancel() { this.#dropBuild(); }

    // Ends the builds and removes the View. Nothing is reported after it.
    close()
    {
        this.#isClosed = true;
        this.#dropBuild();
        this.#precompiled?.job.terminate();
        this.#precompiled = null;
        this.#shown?.remove();
        this.#shown = null;
        this.#files = null;
        removeEventListener('message', this.#receive);
    }

    #report(build, type, details = {})
    {
        if (build && this.#build === build)
            this.#onState({type, text: '', ...details});
    }

    // The next show() may be called from within onState().
    #end(build, type, text)
    {
        if (this.#build !== build)
            return;

        this.#dropBuild();
        this.#onState({type, text});
    }

    #dropBuild()
    {
        const build = this.#build;
        this.#build = null;
        build?.job?.terminate();
        build?.frame?.remove();
    }

    // Any number of builds wait for the same download.
    #getFiles(build)
    {
        this.#files ??= loadFiles(progress => this.#report(this.#build, 'downloading', progress))
            .catch(error =>
            {
                this.#files = null;
                throw new Error(`The compiler could not be downloaded: ${error.message}. `
                                + updatedAdvice);
            });

        return this.#files;
    }

    // Returns the side module, or nothing after reporting why there is none.
    async #compile(build, files, source)
    {
        const inputs = {'View.cpp': source};
        const args = [...files.arguments.compile];
        const includes = getIncludes(source);
        const header = await this.#precompile(files, includes);

        if (header)
        {
            // clang looks for the source of a precompiled header as well.
            inputs['Includes.h'] = includes;
            inputs['Includes.pch'] = header;
            args.push('-include-pch', 'Includes.pch');
        }

        const object = await this.#run(
            build, files, [...args, 'View.cpp', '-o', 'View.o'], inputs, 'View.o');

        return object && this.#run(
            build, {...files, sysroot: []},
            [...files.arguments.link, 'View.o', '-o', 'View.wasm'],
            {'View.o': object}, 'View.wasm');
    }

    // Most of the time goes into the headers, and they seldom change: the #includes that
    // the source starts with are compiled once. Returns nothing for a source without any
    // and for those that do not compile, which is then up to the source to report.
    //
    // A later build for the same #includes waits for this, and only others end it.
    #precompile(files, includes)
    {
        if (this.#isClosed || includes === '')
            return null;

        if (this.#precompiled?.includes !== includes)
        {
            this.#precompiled?.job.terminate();
            this.#precompiled = startPrecompiling(files, includes);
        }

        return this.#precompiled.result;
    }

    async #run(build, files, args, inputs, output)
    {
        if (this.#build !== build)
            return null;

        build.job = startCompiler(
            files, args, inputs, output, text => build.output += text);
        const result = await build.job.result;

        if (this.#build !== build || result.status === 'terminated')
            return null;

        if (result.status === 'crashed')
        {
            const reason = result.stackOverflow
                ? 'The compiler used all of the browser\'s stack. The source may nest '
                  + 'templates too deeply.'
                : `The compiler crashed: ${result.message}`;

            this.#end(build, 'loadError', `${build.output}${reason}`);
            return null;
        }

        const file = result.files[output];

        if (result.exitCode !== 0 || !file)
        {
            this.#end(build, 'compileError', build.output);
            return null;
        }

        return file;
    }

    // The new frame has its full size and is drawn, as a View needs both to start, but is
    // not seen. One that is not displayed would get no frames.
    #open(build, module)
    {
        const frame = document.createElement('iframe');
        frame.title = 'View';
        frame.style = 'position: absolute; inset: 0; width: 100%; height: 100%; border: 0; '
                      + 'opacity: 0; pointer-events: none';
        frame.src = new URL('WebViewHost.html', import.meta.url);

        // A page for an error also loads, and would never send a message.
        frame.onload = () =>
        {
            if (!frame.contentDocument?.getElementById('canvas'))
                this.#end(build, 'loadError',
                          `The page for the view could not be loaded. ${updatedAdvice}`);
        };

        build.frame = frame;
        build.module = module;
        this.#container.append(frame);
    }

    #receive = ({data, origin, source}) =>
    {
        if (origin !== location.origin || data?.source !== 'WebViewHost')
            return;

        if (source === this.#build?.frame?.contentWindow)
            this.#receiveFromNext(this.#build, data);
        else if (source === this.#shown?.contentWindow)
            this.#receiveFromShown(data);
    };

    #receiveFromShown({type, text})
    {
        if (type === 'error')
            this.#onState({type: 'runtimeError', text});
        else if (type === 'save')
            this.#onSave();
    }

    #receiveFromNext(build, {type, text})
    {
        if (type === 'ready')
        {
            const {buffer} = build.module;
            build.module = null;
            build.frame.contentWindow.postMessage(
                {type: 'load', module: buffer}, location.origin, [buffer]);
        }
        else if (type === 'shown')
            this.#swap(build);
        else if (type === 'error')
            this.#end(build, 'loadError', text);
    }

    async #swap(build)
    {
        if (this.#shown)
            await waitForDrawing();

        // It may have failed by now, or there is a newer source.
        if (this.#build !== build)
            return;

        const previous = this.#shown;
        this.#shown = build.frame;
        this.#shown.style.opacity = 1;
        this.#shown.style.pointerEvents = 'auto';

        // Else the keyboard would be nowhere once the old frame is gone.
        if (previous && document.activeElement === previous)
        {
            this.#shown.contentWindow.focus();
            this.#shown.contentDocument.getElementById('canvas').focus();
        }

        previous?.remove();

        build.frame = null;
        this.#end(build, 'shown', build.output);
    }
}

async function loadFiles(onProgress)
{
    // Asks the server whether the browser's copy is still right, as these have no hash in
    // their address.
    const load = async name =>
    {
        const response = await fetch(new URL(name, import.meta.url), {cache: 'no-cache'});

        if (!response.ok)
            throw new Error(`${response.url}: ${response.status} ${response.statusText}`);

        return response;
    };

    const [{module, script, sysroot}, viewSysroot, viewArguments] = await Promise.all([
        loadCompiler(onProgress),
        load('WebView.sysroot').then(response => response.arrayBuffer()),
        load('WebViewArguments.json').then(response => response.json()),
    ]);

    return {module, script, sysroot: [sysroot, viewSysroot], arguments: viewArguments};
}

function startCompiler({module, script, sysroot}, args, files, output, onOutput)
{
    return startWasmJob({
        module,
        args: ['EmbeddedCompiler', ...args],
        files,
        outputs: [output],
        onOutput,
        createWorker: () => new Worker(new URL('CompilerWorker.js', import.meta.url)),
        resources: {script, sysroot},
    });
}

// The instance of the compiler that uses the header has files of other times.
function startPrecompiling(files, includes)
{
    const job = startCompiler(
        files,
        [...files.arguments.compile, '-fpch-instantiate-templates',
         '-Xclang', '-fno-pch-timestamp', '-x', 'c++-header', 'Includes.h',
         '-o', 'Includes.pch'],
        {'Includes.h': includes}, 'Includes.pch');

    return {
        includes,
        job,
        result: job.result.then(
            ({exitCode, files: made}) => exitCode === 0 ? made['Includes.pch'] : null),
    };
}

const waitForDrawing = () => new Promise(resolve =>
{
    setTimeout(resolve, drawingTime);
    requestAnimationFrame(() => requestAnimationFrame(resolve));
});
