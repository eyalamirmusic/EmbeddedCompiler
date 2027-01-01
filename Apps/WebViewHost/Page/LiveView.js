// Compiles the source of an eacp View in workers, and shows the View in a frame:
//
//     const view = new LiveView(container, {onState: ({type, text}) => showState(type, text)});
//     view.show(source);
//     view.show(changedSource);
//
// The source can also be several files, of a folder that the #includes start from:
//
//     view.showFiles({'Flower.cpp': source, 'Shared/Palette.h': header});
//
// The View that was shown last stays, and runs on, until the next one is in its window.

import {loadCompiler} from './Downloads.js';
import {splitIncludes} from './Includes.js';
import {checkPath} from './RunCompiler.js';
import {startWasmJob} from './WasmJob/WasmJob.js';

const updatedAdvice = 'The site may have been updated: copy your source and reload the page.';

// Given to a View that replaces another, to draw before it is seen. Frames do not come
// while the page is in the background.
const drawingTime = 250;

// Each compiler at work has its own copy of all headers in memory.
const maxCompilers = Math.min(4, navigator.hardwareConcurrency ?? 1);

// Beside the source whose #includes it has, as "these" are looked for there first.
const includesName = 'LiveView.includes.h';

export class LiveView
{
    #container;
    #onState;
    #onSave;
    #files = null;
    #precompiled = null;
    #shared = new Map();
    #objects = new Map();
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
    show(source) { return this.showFiles({'View.cpp': source}); }

    // show() for an object of the text for each path, which is relative to the folder and
    // has / between names. All .cpp, .cc and .cxx files are compiled and make one View, so
    // one of them has EACP_RELOADABLE. The others are there to be included.
    //
    // Compiles only the sources that changed since the last call, or all of them if another
    // file did.
    async showFiles(sources)
    {
        if (this.#isClosed)
            return;

        this.#dropBuild();

        const build = {jobs: new Set(), frame: null, module: null, output: ''};
        this.#build = build;

        try
        {
            const files = await this.#getFiles(build);

            if (this.#build !== build)
                return;

            this.#report(build, 'building');
            const module = await this.#makeModule(build, files, sources);

            if (module && this.#build === build)
                this.#open(build, module);
        }
        catch (error)
        {
            this.#end(build, 'loadError', String(error?.message ?? error));
        }
    }

    // Ends a show() that has not ended, which then reports nothing more. The View that was
    // shown last stays. What the next builds can use stays or goes on: the download, the
    // headers and the sources that have been compiled.
    cancel() { this.#dropBuild(); }

    // Ends the builds and removes the View. Nothing is reported after it.
    close()
    {
        this.#isClosed = true;
        this.#dropBuild();
        this.#forgetCompiled();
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
        build?.jobs.forEach(job => job.terminate());
        build?.frame?.remove();
    }

    #forgetCompiled()
    {
        this.#precompiled?.job.terminate();
        this.#precompiled = null;
        this.#objects.clear();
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
    async #makeModule(build, files, sources)
    {
        Object.keys(sources).forEach(checkPath);
        const paths = Object.keys(sources).filter(isSource).sort();

        if (paths.length === 0)
        {
            this.#end(build, 'compileError', 'There are no .cpp, .cc or .cxx files.');
            return null;
        }

        this.#forgetChanged(sources);
        const errors = await this.#compileSources(
            build, files, sources, paths.filter(path => !this.#objects.has(path)));

        if (this.#build !== build)
            return null;

        const getOutput = results =>
            paths.map(path => results.get(path)?.output ?? '').join('');

        if (errors.size > 0)
        {
            this.#end(build, 'compileError', getOutput(errors));
            return null;
        }

        build.output = getOutput(this.#objects);
        return this.#link(build, files, paths);
    }

    // A file that is not compiled itself can be included by any other.
    #forgetChanged(sources)
    {
        const shared = getShared(sources);

        if (!isSameMap(shared, this.#shared))
        {
            this.#forgetCompiled();
            this.#shared = shared;
        }

        for (const [path, {source}] of this.#objects)
            if (sources[path] !== source)
                this.#objects.delete(path);
    }

    // Returns the results of those that have errors. The others are kept, also when a newer
    // build ends this one.
    async #compileSources(build, files, sources, paths)
    {
        const errors = new Map();
        const waiting = [...paths];

        const compileWaiting = async () =>
        {
            while (waiting.length > 0 && this.#build === build)
            {
                const path = waiting.shift();
                const result = await this.#compile(
                    build, files, sources, path, paths.length === 1);

                if (result?.file)
                    this.#objects.set(path, {...result, source: sources[path]});
                else if (result)
                    errors.set(path, result);
            }
        };

        await Promise.all(Array.from({length: maxCompilers}, compileWaiting));
        return errors;
    }

    async #compile(build, files, sources, path, isOnlyOne)
    {
        const inputs = {...sources};
        const args = [...files.arguments.compile, '-I.'];
        const {includes, rest} = splitIncludes(sources[path]);
        const header = await this.#precompile(files, sources, path, includes, isOnlyOne);

        if (header)
        {
            // clang looks for the source of a precompiled header as well. The source itself
            // no longer has the #includes, as not every header can be included twice.
            const name = getFolder(path) + includesName;
            inputs[path] = rest;
            inputs[name] = includes;
            inputs[`${name}.pch`] = header;
            args.push('-include-pch', `${name}.pch`);
        }

        // Without the folder the name could be taken for an option.
        const input = /^[-@]/.test(path) ? `./${path}` : path;
        const output = getObjectName(path);

        return this.#run(build, files, [...args, input, '-o', `./${output}`], inputs, output,
                         `${path}: `);
    }

    async #link(build, files, paths)
    {
        const objects = paths.map(path => [getObjectName(path), this.#objects.get(path).file]);
        const names = objects.map(([name]) => /^[-@]/.test(name) ? `./${name}` : name);
        const result = await this.#run(
            build, {...files, sysroot: []},
            [...files.arguments.link, ...names, '-o', 'View.wasm'],
            Object.fromEntries(objects), 'View.wasm');

        if (!result)
            return null;

        build.output += result.output;

        if (!result.file)
            this.#end(build, 'compileError', build.output);

        return result.file;
    }

    // Most of the time goes into the headers, and they seldom change: the #includes that
    // the source starts with are compiled once. Returns nothing for a source without any
    // and for those that do not compile, which is then up to the source to report.
    //
    // This takes longer than compiling the source once and the result is large, so there is
    // only one: of the source that was last compiled alone, which is the one being edited.
    //
    // A later build for the same #includes waits for this, and only others end it.
    #precompile(files, sources, path, includes, isOnlyOne)
    {
        if (this.#isClosed || includes === '')
            return null;

        const key = getFolder(path) + includesName + includes;

        if (this.#precompiled?.key !== key)
        {
            if (!isOnlyOne)
                return null;

            this.#precompiled?.job.terminate();
            this.#precompiled = {key, ...startPrecompiling(files, sources, path, includes)};
        }

        return this.#precompiled.result;
    }

    // Returns what the compiler wrote, and the file if it made one. Returns nothing if the
    // build has ended, as it does when the compiler crashes.
    async #run(build, files, args, inputs, name, crashPrefix = '')
    {
        if (this.#build !== build)
            return null;

        let output = '';
        const job = startCompiler(files, args, inputs, name, text => output += text);
        build.jobs.add(job);
        const result = await job.result;
        build.jobs.delete(job);

        if (this.#build !== build || result.status === 'terminated')
            return null;

        output = withoutDots(output);

        if (result.status === 'crashed')
        {
            const reason = result.stackOverflow
                ? 'The compiler used all of the browser\'s stack. The source may nest '
                  + 'templates too deeply.'
                : `The compiler crashed: ${result.message}`;

            this.#end(build, 'loadError', `${output}${crashPrefix}${reason}`);
            return null;
        }

        return {output, file: result.exitCode === 0 ? result.files[name] : undefined};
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
function startPrecompiling(files, sources, path, includes)
{
    const name = getFolder(path) + includesName;
    const made = `${name}.pch`;
    let output = '';

    const job = startCompiler(
        files,
        [...files.arguments.compile, '-I.', '-fpch-instantiate-templates',
         '-Xclang', '-fno-pch-timestamp', '-x', 'c++-header', `./${name}`, '-o', `./${made}`],
        {...sources, [name]: includes}, made, text => output += text);

    // Warnings in the user's own headers would be seen only this once. Without the result
    // every build has them.
    const canUse = () => output === '' || Object.keys(sources).length === 1;

    return {
        job,
        result: job.result.then(
            result => result.exitCode === 0 && canUse() ? result.files[made] : null),
    };
}

const isSource = path => /\.(cpp|cc|cxx)$/i.test(path);
const getFolder = path => path.slice(0, path.lastIndexOf('/') + 1);

// Has all of the source's name: the linker's errors show it, and it is not that of another.
const getObjectName = path => `${path}.o`;

// What a change to compiles all again: the files that are not sources, and those too once
// any file includes one.
function getShared(sources)
{
    const includesSource = /^[ \t]*#[ \t]*include[ \t]*[<"][^>"\n]+\.(cpp|cc|cxx)[>"]/im;
    const areShared = Object.values(sources).some(text => includesSource.test(text));

    return new Map(Object.entries(sources).filter(([path]) => areShared || !isSource(path)));
}

const isSameMap = (first, second) =>
    first.size === second.size
    && [...first].every(([key, value]) => second.has(key) && second.get(key) === value);

// clang writes ./Shared/Palette.h for what it finds from the folder it runs in.
const withoutDots = output =>
    output.replace(/^((?:In file included from )?)\.\/(?=.*:\d+:)/gm, '$1');

const waitForDrawing = () => new Promise(resolve =>
{
    setTimeout(resolve, drawingTime);
    requestAnimationFrame(() => requestAnimationFrame(resolve));
});
