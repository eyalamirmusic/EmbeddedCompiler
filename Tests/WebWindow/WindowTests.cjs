// Tests the window in Chrome, with a screenshot after a build if there is a path for it:
// WindowTests.cjs <chrome> <folder of the site, or its address> [screenshot.png]
//
// A canvas has no text to read, so the tests copy it from the window to the clipboard.

const assert = require('node:assert/strict');
const fs = require('node:fs');
const test = require('node:test');
const {setTimeout: sleep} = require('node:timers/promises');
const {Browser, waitFor} = require('../WebCompiler/Browser.cjs');
const {slowSource} = require('../WebCompiler/SlowSource.cjs');
const {createInput, modifiers} = require('./Input.cjs');
const {startStaticServer} = require('./StaticServer.cjs');

const [chrome, page, screenshot] = process.argv.slice(2);

// The layout of MainView.
const toolbarHeight = 44;
const sourceShare = 0.68;

// WebGPU without a graphics card, with the options that eacp's Launch.mjs explains.
const webGpuOptions = [
    '--enable-unsafe-webgpu',
    ...(process.platform === 'linux'
            ? ['--enable-features=Vulkan', '--use-vulkan=swiftshader',
               '--use-webgpu-adapter=swiftshader', '--use-angle=swiftshader']
            : []),
];

let server = null;
let browser = null;
let address = page;

const {click, press, pressWithControl, type, setClipboard, copy, copyAll} =
    createInput(() => browser);

const getPageOutput = () =>
    browser.evaluate('document.getElementById("output").textContent');

const getCanvas = () => browser.evaluate(`(() =>
{
    const {left, top, width, height} =
        document.getElementById('canvas').getBoundingClientRect();
    return {left, top, width, height};
})()`);

async function getAreas()
{
    const {left, top, width, height} = await getCanvas();
    const sourceTop = top + toolbarHeight;
    const logTop = sourceTop + (height - toolbarHeight) * sourceShare;

    return {
        build: {x: left + 50, y: top + 22},
        cancel: {x: left + 142, y: top + 22},
        source: {x: left + width * 0.6, y: (sourceTop + logTop) / 2},
        log: {x: left + width * 0.6, y: (logTop + top + height) / 2},
    };
}

async function replaceAll(text)
{
    await click((await getAreas()).source);
    await setClipboard(text);
    await pressWithControl('KeyA');
    await pressWithControl('KeyV');
}

async function takeScreenshot()
{
    // The window draws in the next frames.
    await sleep(500);

    const {left, top, width, height} = await getCanvas();
    const {data} = await browser.send('Page.captureScreenshot', {
        clip: {x: left, y: top, width, height, scale: 1},
    });
    return Buffer.from(data, 'base64');
}

const setSize = (width, height) => browser.send(
    'Emulation.setDeviceMetricsOverride',
    {width, height, deviceScaleFactor: 1, mobile: false});

const clickOn = async area => click((await getAreas())[area]);

async function build(source)
{
    await replaceAll(source);
    await clickOn('build');
}

// The first build also downloads the compiler.
async function waitForLog(pattern)
{
    let text = '';

    const matches = async () =>
    {
        await clickOn('log');
        text = await copyAll();
        return pattern.test(text);
    };

    try
    {
        await waitFor(matches, `the log ${pattern}`);
        return text;
    }
    catch (error)
    {
        throw new Error(`${error.message}, which has ${JSON.stringify(text.slice(-500))}`);
    }
}

let builds = 0;

async function checkBuilds()
{
    const text = `build ${++builds}`;
    await build(`#include <iostream>\nint main() { std::cout << "${text}\\n"; }\n`);
    await waitForLog(new RegExp(`^${text}\\n\\[Exit code 0\\]$`));
}

// By the colour of the text beside the buttons: 'good', 'bad' or 'neutral'.
async function getStatusTone()
{
    const image = (await takeScreenshot()).toString('base64');

    return browser.evaluate(`(async () =>
    {
        const response = await fetch('data:image/png;base64,${image}');
        const image = await createImageBitmap(await response.blob());
        const context = new OffscreenCanvas(300, ${toolbarHeight}).getContext('2d');
        context.drawImage(image, -200, 0);

        const {data} = context.getImageData(0, 0, 300, ${toolbarHeight});
        let green = 0;
        let red = 0;

        for (let index = 0; index < data.length; index += 4)
        {
            green += data[index + 1] > data[index] + 50;
            red += data[index] > data[index + 1] + 50;
        }

        return green > 20 ? 'good' : red > 20 ? 'bad' : 'neutral';
    })()`);
}

const waitForTone = tone => waitFor(
    async () => await getStatusTone() === tone, `the status to look ${tone}`);

async function openWindow()
{
    await browser.send('Page.navigate', {url: address});
    await waitFor(() => browser.evaluate('document.body?.classList.contains("claimed")'),
                  'the window to open');
    await waitFor(() => browser.evaluate(
                      'document.querySelectorAll("canvas[id*=-view-]").length === 3'),
                  'the toolbar, the editor and the log');

    // Without WebGPU the window takes input, too, but nobody would see it.
    assert.equal(await browser.evaluate('document.getElementById("status").textContent'),
                 'EmbeddedCompiler running');
}

test.before(async () =>
{
    if (!/^https?:/.test(page))
    {
        server = await startStaticServer(page);
        address = server.address;
    }

    browser = await Browser.start(chrome, webGpuOptions);
    await browser.send('Browser.grantPermissions', {
        permissions: ['clipboardReadWrite', 'clipboardSanitizedWrite'],
    });
    await browser.send('Emulation.setFocusEmulationEnabled', {enabled: true});
    await setSize(1000, 760);
});

test.after(async () =>
{
    server?.stop();
    await browser?.close();
});

test.beforeEach(openWindow);

test.afterEach(async () =>
{
    assert.doesNotMatch(await getPageOutput(), /WebGPU: |aborted|page error|unhandled/);
});

test('opens with the example', async () =>
{
    await click((await getAreas()).source);
    assert.match(await copyAll(), /^#include <iostream>\n[^]*int main\(\)/);
});

test('has a page of its own, which the window fills', async () =>
{
    assert.equal(await browser.evaluate('document.title'), 'EmbeddedCompiler');

    const {left, top, width, height} = await getCanvas();
    assert.deepEqual({left, top, width}, {left: 0, top: 0, width: 1000});
    assert.ok(height > 730, `${height}`);
});

test('links to the licence texts', async () =>
{
    const text = await browser.evaluate(`(async () =>
    {
        const link = [...document.links].find(({textContent}) => textContent === 'Licences');
        const response = await fetch(link.href);
        return response.ok ? response.text() : '';
    })()`);

    assert.match(text, /Apache License/);
    assert.match(text, /<h2>wasi-libc\/LICENSE<\/h2>/);
});

test('types and deletes', async () =>
{
    await replaceAll('int ');
    await type('valuex');
    await press('Backspace');
    await press('Enter', {text: '\r'});
    await type('a');

    assert.equal(await copyAll(), 'int value\na');
});

test('copies, cuts and pastes a selection', async () =>
{
    await replaceAll('one two');
    await press('ArrowLeft', {held: modifiers.shift});
    await press('ArrowLeft', {held: modifiers.shift});
    await press('ArrowLeft', {held: modifiers.shift});
    assert.equal(await copy(), 'two');

    await pressWithControl('KeyX');
    await press('Home');
    await pressWithControl('KeyV');
    assert.equal(await copyAll(), 'twoone ');
});

test('undoes', async () =>
{
    await replaceAll('before');
    await setClipboard(' after');
    await press('End');
    await pressWithControl('KeyV');
    await pressWithControl('KeyZ');

    assert.equal(await copyAll(), 'before');
});

test('takes Command for shortcuts, too', async () =>
{
    await replaceAll('text');
    await setClipboard('nothing was copied');
    await press('KeyA', {held: modifiers.command});
    await press('KeyC', {held: modifiers.command});

    assert.equal(await browser.evaluate('navigator.clipboard.readText()'), 'text');
});

test('selects with the mouse and scrolls', async () =>
{
    const lines = Array.from({length: 200}, (_, index) => `line ${index}`);
    await replaceAll(lines.join('\n'));

    const {source} = await getAreas();
    const wheel = deltaY => browser.send(
        'Input.dispatchMouseEvent', {type: 'mouseWheel', ...source, deltaX: 0, deltaY});

    // Drags from behind the line's end to its start.
    const copyLineUnderMouse = async () =>
    {
        const drag = (type, x) => browser.send(
            'Input.dispatchMouseEvent',
            {type, x, y: source.y, button: 'left', buttons: 1, clickCount: 1});

        // Not a double click with the one before.
        await sleep(500);
        await drag('mousePressed', source.x);
        await drag('mouseMoved', source.x / 2);
        await drag('mouseMoved', 5);
        await drag('mouseReleased', 5);
        return copy();
    };

    await wheel(-100_000);
    const atTheTop = await copyLineUnderMouse();
    assert.match(atTheTop, /^line [1-3]?\d$/);

    await wheel(1000);
    const further = await copyLineUnderMouse();
    assert.match(further, /^line \d+$/);
    assert.ok(Number(further.slice(5)) > Number(atTheTop.slice(5)) + 20,
              `${atTheTop}, then ${further}`);
});

test('follows the size of the page', async () =>
{
    await setSize(700, 500);

    try
    {
        await waitFor(async () => (await getCanvas()).width === 700, 'the new size');
        await sleep(300);

        // The log is where it belongs in the new layout, and cannot be edited.
        await click((await getAreas()).log);
        await type('a');
        assert.equal(await copyAll(), 'nothing was copied');

        await click((await getAreas()).source);
        assert.match(await copyAll(), /^#include/);
    }
    finally
    {
        await setSize(1000, 760);
    }
});

test('builds and runs the example', async () =>
{
    await clickOn('build');
    await waitForLog(/^The answer is 42\n\[Exit code 0\]$/);
    assert.equal(await getStatusTone(), 'good');

    if (screenshot)
        fs.writeFileSync(screenshot, await takeScreenshot());
});

test('takes the compiler from the cache after a reload', async () =>
{
    // Tells the cached file from the server's by breaking it.
    await browser.evaluate(`(async () =>
    {
        const cache = await caches.open('WebCompiler');
        const [address] = (await cache.keys()).filter(({url}) => url.includes('.wasm'));
        await cache.put(address, new Response('broken'));
    })()`);
    await clickOn('build');
    await waitForLog(/^The compiler crashed: /);

    await browser.evaluate('caches.delete("WebCompiler")');
    await openWindow();
    await checkBuilds();
});

test('cancels the download', async () =>
{
    await browser.evaluate('caches.delete("WebCompiler")');
    await openWindow();
    await clickOn('build');
    await clickOn('cancel');
    await checkBuilds();
});

test('says so when the site was updated', async context =>
{
    if (!server)
        return context.skip('only the server of this test can lose its files');

    const removeFiles = async () =>
    {
        server.setHasFiles(false);
        await browser.send('Network.clearBrowserCache');
    };
    const advice = /updated: copy your source and reload the page\.$/;

    try
    {
        // Before the compiler was downloaded, after it was, and while the page loads.
        await removeFiles();
        await clickOn('build');
        await waitForLog(new RegExp(`^The compiler could not be .+${advice.source}`));

        server.setHasFiles(true);
        await checkBuilds();
        await removeFiles();
        await clickOn('build');
        await waitForLog(new RegExp(`^The compiler crashed: .+${advice.source}`));

        await browser.send('Page.navigate', {url: address});
        await waitFor(() => browser.evaluate(
                          'document.getElementById("updated")?.hidden === false'),
                      'the page to say that it was updated');
    }
    finally
    {
        server.setHasFiles(true);
    }
});

test('shows errors in the source, and then builds the corrected one', async () =>
{
    await build('int main() { return missing; }\n');
    await waitForLog(/^main\.cpp:1:21: error: use of undeclared identifier 'missing'\n/);
    await waitForTone('bad');

    await checkBuilds();
});

test('shows an exit code that is not 0', async () =>
{
    await build('#include <cstdio>\nint main() { std::printf("three"); return 3; }\n');
    await waitForLog(/^three\n\[Exit code 3\]$/);
    await waitForTone('bad');
});

test('shows a crash of the program', async () =>
{
    await build('#include <cstdio>\n#include <cstdlib>\n'
                + 'int main() { std::puts("before"); std::fflush(stdout); std::abort(); }\n');
    await waitForLog(/^before\n\[The program crashed: .+\]$/);
    await waitForTone('bad');
    await checkBuilds();
});

test('cancels a compilation', async () =>
{
    await checkBuilds();
    await build(slowSource);
    await sleep(1000);
    await clickOn('cancel');

    // Build does nothing while another build is running.
    await checkBuilds();
});

// Notes what each compilation gets of the cache and what it returns. With breaksCache, a
// compiler that is told to use the cache crashes.
const watchCompilations = (breaksCache = false) => browser.evaluate(`(() =>
{
    const post = Worker.prototype.postMessage;
    const listCache = files =>
        [...files].filter(([path]) => path.startsWith('/compile-cache/'))
            .map(([path, content]) => ({path, size: content.length}));
    const list = files => listCache(files).filter(({path}) => path.endsWith('.pch'));

    // Runs in the worker, whose source is a Blob.
    function breakCache()
    {
        const load = importScripts;

        globalThis.importScripts = script =>
        {
            load(script);
            const create = createWebCompiler;

            globalThis.createWebCompiler = async options =>
            {
                const compiler = await create(options);
                const {callMain} = compiler;

                compiler.callMain = args =>
                {
                    if (args.some(argument => argument.startsWith('--compile-cache=')))
                        throw new Error('broken');

                    return callMain(args);
                };

                return compiler;
            };
        };
    }

    if (${breaksCache})
        globalThis.Blob = class extends Blob
        {
            constructor(parts, options)
            {
                super([\`(\${breakCache})();\\n\`, ...parts], options);
            }
        };

    globalThis.compilations = [];

    Worker.prototype.postMessage = function(message, ...rest)
    {
        if (message.args?.includes('c++'))
        {
            const start = performance.now();
            const compilation = {
                usesCache: message.args.some(
                    argument => argument.startsWith('--compile-cache=')),
                given: list(message.files),
            };
            compilations.push(compilation);

            this.addEventListener('message', ({data}) =>
            {
                if (data.type !== 'exited')
                    return;

                compilation.returned = list(data.files);
                compilation.allReturned = listCache(data.files);
                compilation.time = Math.round(performance.now() - start);
            });
        }

        post.call(this, message, ...rest);
    };
})()`);

const getCompilations = () => browser.evaluate('compilations');

test('precompiles the #includes for the next build', async () =>
{
    await watchCompilations();
    await checkBuilds();
    await checkBuilds();
    await build('#include <iostream>\nint main() { return missing; }\n');
    await waitForLog(/^main\.cpp:2:21: error: use of undeclared identifier 'missing'\n/);

    const includes = '#include <iostream>\n#include <string>\n';
    await build(`${includes}int main() { std::cout << std::string(3, 'a'); }\n`);
    await waitForLog(/^aaa\n\[Exit code 0\]$/);
    await build(`${includes}int main() { std::cout << std::string(3, 'b'); }\n`);
    await waitForLog(/^bbb\n\[Exit code 0\]$/);

    const compilations = await getCompilations();
    console.log(`compiled in ${compilations.map(({time}) => time).join(', ')} ms`);

    const [first, second, failing, changed, last] = compilations;
    const isUsedFrom = (previous, compilation) =>
    {
        assert.deepEqual(compilation.given, previous);

        // Without content, as the page has it already.
        assert.deepEqual(compilation.returned, [{path: previous[0].path, size: 0}]);
    };

    assert.deepEqual(first.given, []);
    assert.equal(first.returned.length, 1);
    console.log(`precompiled ${first.returned[0].size} bytes`);
    isUsedFrom(first.returned, second);
    isUsedFrom(first.returned, failing);

    // Only what the latest build used is kept.
    assert.equal(changed.returned.length, 1);
    assert.notEqual(changed.returned[0].path, first.returned[0].path);
    isUsedFrom(changed.returned, last);
});

test('does not compile an unchanged source again', async () =>
{
    const getSource = text =>
        `#include <iostream>\nint main() { std::cout << "${text}"; }\n`;
    const isFinished = count => browser.evaluate(
        `compilations.length === ${count} && compilations.at(-1).returned !== undefined`);

    await watchCompilations();

    for (const [index, text] of ['same', 'same', 'other'].entries())
    {
        await build(getSource(text));
        await waitFor(() => isFinished(index + 1), 'the compilation');
        await waitForLog(new RegExp(`^${text}\\n\\[Exit code 0\\]$`));
    }

    const compilations = await getCompilations();
    console.log(`compiled in ${compilations.map(({time}) => time).join(', ')} ms`);

    const [first, unchanged, edited] = compilations.map(({allReturned}) => allReturned);
    const findObject = files => files.find(({path}) => path.endsWith('.o'));
    assert.ok(findObject(first)?.size > 0);

    // A compilation writes at least the list of what it has read.
    assert.deepEqual(unchanged, first.map(({path}) => ({path, size: 0})));

    assert.ok(findObject(edited)?.size > 0);
    assert.notEqual(findObject(edited).path, findObject(first).path);
});

test('keeps what is precompiled when a build is cancelled', async () =>
{
    await watchCompilations();
    await checkBuilds();
    await build(slowSource);
    await sleep(1000);
    await clickOn('cancel');
    await checkBuilds();

    const [first, cancelled, last] = await getCompilations();
    assert.equal(first.returned.length, 1);
    assert.equal(cancelled.returned, undefined);
    assert.deepEqual(last.given, first.returned);
});

test('builds without the cache after it has crashed', async () =>
{
    await watchCompilations(true);
    await checkBuilds();
    await checkBuilds();

    const compilations = await getCompilations();
    assert.deepEqual(compilations.map(({usesCache}) => usesCache), [true, false]);
});

test('shows a crash of the compiler once', async () =>
{
    await watchCompilations();
    await checkBuilds();
    await build('#include <iostream>\n#pragma clang __debug crash\nint main() {}\n');
    await waitForLog(/^The compiler crashed: [^\n]+$/);
    await checkBuilds();

    const compilations = await getCompilations();
    assert.ok(compilations.at(-1).usesCache);
    assert.equal(compilations.at(-1).returned[0].size, 0);
});

test('shows a fatal error of LLVM as without the cache', async () =>
{
    const show = async breaksCache =>
    {
        await openWindow();
        await watchCompilations(breaksCache);
        await checkBuilds();
        await build('#include <iostream>\n#pragma clang __debug llvm_fatal_error\n'
                    + 'int main() {}\n');
        const text = await waitForLog(/^fatal error: error in backend: [^]*\n$/);
        await checkBuilds();

        const compilations = await getCompilations();
        assert.deepEqual(compilations.map(({usesCache}) => usesCache),
                         [true, !breaksCache, !breaksCache]);
        return text;
    };

    assert.equal(await show(false), await show(true));
});

test('cancels a program that does not end', async () =>
{
    await build('#include <iostream>\n'
                + 'int main() { std::cout << "started" << std::endl; while (true) {} }\n');
    await waitForLog(/^started\n$/);
    await clickOn('cancel');
    await waitForLog(/^started\n\[Stopped\]$/);
    await checkBuilds();
});

test('stops a program that writes without an end', async () =>
{
    const statements = {
        long: 'std::puts("again and again");',

        // Each character is a write of its own.
        short: 'std::fputc(\'a\', stderr);',
    };

    for (const [name, statement] of Object.entries(statements))
    {
        await checkBuilds();
        await build(`#include <cstdio>\nint main() { while (true) ${statement} }\n`);

        // The longest that the page did nothing else.
        await browser.evaluate(`(() =>
        {
            let last = performance.now();
            globalThis.longestPause = 0;
            globalThis.pauseTimer = setInterval(() =>
            {
                const now = performance.now();
                longestPause = Math.max(longestPause, now - last);
                last = now;
            }, 10);
        })()`);
        await sleep(3000);
        await waitForLog(/\[Stopped: the program wrote too much\]$/);

        const pause = await browser.evaluate('clearInterval(pauseTimer), longestPause');
        console.log(`longest pause with ${name} writes: ${Math.round(pause)} ms`);
        assert.ok(pause < 2000, `${pause} ms`);
    }

    await checkBuilds();
});
