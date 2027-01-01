// Changes the source of a View on a page in Chrome:
// LiveViewTests.cjs <chrome> <folder of the site to serve> <Views.cpp> <folder of a View>

const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const test = require('node:test');
const {setTimeout: sleep} = require('node:timers/promises');
const {SitePage, waitFor} = require('./SitePage.cjs');

const [chrome, site, views, sampleFolder] = process.argv.slice(2);
const demo = fs.readFileSync(views, 'utf8');

const sample = Object.fromEntries(
    ['Flower.cpp', 'Palette.cpp', 'Shared/Palette.h']
        .map(name => [name, fs.readFileSync(path.join(sampleFolder, name), 'utf8')]));

const red = [255, 0, 0];
const green = [0, 255, 0];
const blue = [0, 0, 255];

// Returns a View that fills itself with a colour.
const withColour = ([r, g, b], {before = '', made = 'return new ColourView;'} = {}) => `
${before}
#include <eacp/Core/Plugins/ReloadableEntry.h>
#include <eacp/GPU/GPU.h>
#include <stdexcept>

using namespace eacp;

namespace
{
struct ColourView final : GPU::GPUView
{
    void render(GPU::Frame& frame) override
    {
        frame.beginPass({.clearColor = {${r / 255}, ${g / 255}, ${b / 255}}});
    }
};

Graphics::View* makeView()
{
    ${made}
}
}

EACP_RELOADABLE(makeView)
`;

let page = null;

// The source is a string, or an object with the text of each file.
const show = source => page.evaluate(
    `void view.${typeof source === 'string' ? 'show' : 'showFiles'}(${JSON.stringify(source)})`);
const getStates = () => page.evaluate('states');
const ends = ['shown', 'compileError', 'loadError', 'runtimeError'];

// Returns the last state of a source, after those on the way to it.
async function waitForEnd()
{
    const states = await waitFor(async () =>
    {
        const all = await getStates();
        return ends.includes(all.at(-1)?.type) && all;
    }, 'the end of the build');

    const types = states.map(({type}) => type).filter(type => type !== 'downloading');
    assert.deepEqual(types, ['building', types.at(-1)], JSON.stringify(states));

    return states.at(-1);
}

async function build(source)
{
    await page.evaluate('void (states.length = commands.length = 0)');
    await show(source);
    return waitForEnd();
}

// What the last build() ran the compiler for: the sources that it compiled, in the order of
// their names, and 'headers' for the #includes of one.
async function getCompiled()
{
    const commands = await page.evaluate('commands');
    const getInput = args => args.includes('c++-header') ? 'headers' : args.at(-3);

    assert.equal(commands.filter(args => args[1] === 'ld').length <= 1, true);
    return commands.filter(args => args[1] !== 'ld').map(getInput).sort();
}

async function checkShows(source, text = '')
{
    const state = await build(source);
    assert.deepEqual(state, {type: 'shown', text});
}

async function checkFails(source, type, text)
{
    const state = await build(source);
    assert.equal(state.type, type, state.text);
    assert.match(state.text, text);
    return state.text;
}

const isColour = async colour =>
    JSON.stringify((await page.capture()).middle) === JSON.stringify(colour);

const waitForColour = colour => waitFor(() => isColour(colour), `the colour ${colour}`);

async function checkStays(colour)
{
    await sleep(300);
    assert.ok(await isColour(colour));
    await checkIsClean();
}

// Nothing of an earlier source is left.
async function checkIsClean()
{
    const {frames, workers} = await page.evaluate(
        '({frames: document.querySelectorAll("iframe").length, workers: workers.size})');
    assert.deepEqual({frames, workers}, {frames: 1, workers: 0});
}

const getDocuments = async () =>
{
    await page.browser.send('HeapProfiler.collectGarbage');
    return (await page.browser.send('Memory.getDOMCounters')).documents;
};

test.before(async () =>
{
    page = await SitePage.open(chrome, site);

    await page.evaluate(`(async () =>
    {
        window.workers = new Set();
        window.states = [];
        window.commands = [];

        window.Worker = class extends Worker
        {
            constructor(...args)
            {
                super(...args);
                workers.add(this);
            }

            postMessage(message, ...rest)
            {
                super.postMessage(message, ...rest);
                commands.push(message.args);
            }

            terminate()
            {
                super.terminate();
                workers.delete(this);
            }
        };

        const container = document.createElement('div');
        container.style = 'position: relative; width: 400px; height: 300px';
        document.body.replaceChildren(container);
        document.body.style.margin = 0;

        const {LiveView} = await import(new URL('LiveView.js', location.href));
        window.view = new LiveView(container, {onState: state => states.push(state)});
    })()`);
});

test.after(() => page?.close());

test('shows a view', async () =>
{
    await checkShows(withColour(red));
    await waitForColour(red);
    await checkIsClean();
});

test('shows a changed source instead', async () =>
{
    await checkShows(withColour(green));
    await waitForColour(green);
    await checkIsClean();
});

test('keeps the view after a compile error', async () =>
{
    const text = await checkFails(
        withColour(red, {made: 'return first;\n    return second;'}),
        'compileError', /View\.cpp:\d+:\d+: error: use of undeclared identifier 'first'/);

    assert.match(text, /identifier 'second'[^]*2 errors generated\./);
    await checkStays(green);
});

test('keeps the view when the next factory throws', async () =>
{
    await checkFails(withColour(red, {made: 'throw std::runtime_error {"no luck"};'}),
                     'loadError', /^the view's factory threw: no luck$/);
    await checkStays(green);
});

test('keeps the view when the page lacks a function', async () =>
{
    await checkFails(withColour(red, {before: 'int missing();',
                                      made: 'missing(); return new ColourView;'}),
                     'loadError', /the page does not have _Z7missingv/);
    await checkStays(green);
});

test('reports an #include that does not exist', async () =>
{
    await checkFails(withColour(red, {before: '#include <no_such_header>'}),
                     'compileError', /View\.cpp:2:10: fatal error: 'no_such_header' file not/);
    await checkStays(green);
});

test('returns the warnings of a view that it shows', async () =>
{
    const state = await build(withColour(blue, {made: '#warning look here\nreturn new ColourView;'}));
    assert.equal(state.type, 'shown', state.text);
    assert.match(state.text, /warning: look here/);
    await waitForColour(blue);
});

test('compiles a source that does not start with its #includes', async () =>
{
    await checkShows(withColour(red, {
        before: '#undef NDEBUG\n#include <cassert>',
        made: 'assert(true);\n    return new ColourView;'}));
    await waitForColour(red);
});

test('compiles a source without any #include', () =>
    checkFails('int vector;\nint string = missing;\n', 'compileError', /identifier 'missing'/));

test('shows only the last of several sources', async () =>
{
    // The last one comes when the frame of the one before has been added.
    await page.evaluate(`(() =>
    {
        states.length = 0;
        new MutationObserver((changes, observer) =>
        {
            observer.disconnect();
            view.show(${JSON.stringify(withColour(green))});
        }).observe(document.querySelector('iframe').parentElement, {childList: true});
    })()`);
    await show(withColour(red));
    await show(withColour(red, {made: 'return missing;'}));
    await sleep(100);
    await show(withColour(blue));

    await waitFor(async () =>
        (await getStates()).some(({type}) => ends.includes(type)), 'the last source');
    await sleep(1000);

    const types = (await getStates()).map(({type}) => type);
    assert.deepEqual(types.filter(type => type !== 'building'), ['shown']);
    assert.ok(await isColour(green));
    await checkIsClean();
});

test('reports a view that fails after it was shown', async () =>
{
    const source = `
#include <eacp/Core/Plugins/ReloadableEntry.h>
#include <eacp/GPU/GPU.h>

namespace
{
struct BrokenView final : eacp::GPU::GPUView
{
    BrokenView() { setContinuous(true); }
    void update(eacp::Threads::FrameTime) override
    {
        if (++frames > 60)
            __builtin_trap();
    }
    void render(eacp::GPU::Frame& frame) override { frame.beginPass({}); }
    int frames = 0;
};

eacp::Graphics::View* makeView()
{
    return new BrokenView;
}
}

EACP_RELOADABLE(makeView)
`;
    await page.evaluate('void (states.length = 0)');
    await show(source);

    const states = await waitFor(async () =>
    {
        const all = await getStates();
        return all.at(-1)?.type === 'runtimeError' && all;
    }, 'the error');

    assert.deepEqual(states.map(({type}) => type), ['building', 'shown', 'runtimeError']);
    assert.match(states.at(-1).text, /unreachable/);
});

test('leaves nothing behind after ten changes', async () =>
{
    await checkShows(demo);
    const documents = await getDocuments();

    for (let index = 0; index < 10; ++index)
    {
        await checkShows(demo.replace('rings = 18.f', `rings = ${index + 2}.f`));
        await checkIsClean();
    }

    await waitFor(async () => await getDocuments() <= documents, 'the old frames to go');

    const first = await page.capture();
    await waitFor(async () => (await page.capture()).data !== first.data, 'the view to move');
});

test('compiles the headers of a single source once', async () =>
{
    await checkShows(withColour(red));
    await checkShows(withColour(green));
    assert.deepEqual(await getCompiled(), ['View.cpp']);
    await waitForColour(green);
});

// The sample with the colour of its middle.
const withPalette = ([r, g, b], {before = '', after = ''} = {}) => ({
    ...sample,
    'Palette.cpp': `${before}
#include "Shared/Palette.h"
eacp::Maths::Vec3 Sample::getColour(float) { return {${r / 255}, ${g / 255}, ${b / 255}}; }
${after}`,
});

test('shows a view of several files', async () =>
{
    await checkShows(sample);
    assert.deepEqual(await getCompiled(), ['Flower.cpp', 'Palette.cpp']);
    await waitFor(async () => (await page.capture()).colours > 50, 'the flower');
    await checkIsClean();
});

test('compiles only the source that changed', async () =>
{
    await checkShows(withPalette(red));
    assert.deepEqual(await getCompiled(), ['Palette.cpp', 'headers']);
    await waitForColour(red);

    await checkShows(withPalette(green));
    assert.deepEqual(await getCompiled(), ['Palette.cpp']);
    await waitForColour(green);

    await checkShows(withPalette(green));
    assert.deepEqual(await getCompiled(), []);
});

test('compiles all sources when a header changed', async () =>
{
    const files = withPalette(green);
    files['Shared/Palette.h'] = files['Shared/Palette.h'].replace('petals = 7.f', 'petals = 3.f');
    await checkShows(files);
    assert.deepEqual(await getCompiled(), ['Flower.cpp', 'Palette.cpp']);

    await checkShows({...files, 'Shared/More.h': ''});
    assert.deepEqual(await getCompiled(), ['Flower.cpp', 'Palette.cpp']);

    await checkShows(files);
    assert.deepEqual(await getCompiled(), ['Flower.cpp', 'Palette.cpp']);
});

test('names the file of an error, and compiles only that again', async () =>
{
    const files = withPalette(blue);
    const text = await checkFails({...files, 'Extra/Broken.cpp': 'int a = missing;\n'},
                                  'compileError', /^Extra\/Broken\.cpp:1:9: error: /);
    assert.doesNotMatch(text, /Flower|Palette/);
    await checkStays(green);

    await checkShows({...files, 'Extra/Broken.cpp': 'int a = 1;\n'});
    assert.deepEqual(await getCompiled(), ['Extra/Broken.cpp']);
    await waitForColour(blue);

    await checkShows(files);
    assert.deepEqual(await getCompiled(), []);
});

test('reports the errors of all sources', () => checkFails(
    {'B/Same.cpp': 'int b = missing;', 'A/Same.cpp': 'int a = missing;'},
    'compileError', /^A\/Same\.cpp:1:9: error: [^]*^B\/Same\.cpp:1:9: error: /m));

test('names the header of an error', () => checkFails(
    {...sample, 'Shared/Palette.h': 'int a = missing;\n'},
    'compileError', /^In file included from Flower\.cpp:1:\nShared\/Palette\.h:1:9: error: /m));

test('names the files that define the same', () => checkFails(
    withPalette(red, {after: 'extern "C" void* eacpReloadableTable() { return nullptr; }'}),
    'compileError', /duplicate symbol: eacpReloadableTable[^]*Flower\.cpp\.o[^]*Palette\.cpp\.o/));

test('compiles files with the same name in different folders', async () =>
{
    const files = {
        'Palette.cpp': `#include "Shared/Palette.h"
float getFirst();
float getSecond();
eacp::Maths::Vec3 Sample::getColour(float) { return {getFirst(), getSecond(), 0.f}; }`,
        'First/Part.cpp': '#include "Value.h"\nfloat getFirst() { return value; }',
        'First/Value.h': 'constexpr auto value = 1.f;',
        'Second/Part.cpp': '#include "Value.h"\nfloat getSecond() { return value; }',
        'Second/Value.h': 'constexpr auto value = 0.f;',
    };

    await checkShows({...sample, ...files});
    await waitForColour(red);

    // Alone, so with precompiled headers, of which Value.h cannot be included twice.
    files['Second/Part.cpp'] += '\n';
    await checkShows({...sample, ...files});
    assert.deepEqual(await getCompiled(), ['Second/Part.cpp', 'headers']);
    await waitForColour(red);
});

test('compiles all sources when one is included and changed', async () =>
{
    const files = withPalette(red, {before: '#include "Shared/Values.cpp"'});
    await checkShows({...files, 'Shared/Values.cpp': 'static int value = 1;'});
    await checkShows({...files, 'Shared/Values.cpp': 'static int value = 2;'});
    assert.deepEqual(await getCompiled(), ['Flower.cpp', 'Palette.cpp', 'Shared/Values.cpp']);
});

test('repeats the warnings of files that did not change', async () =>
{
    const files = withPalette(red, {after: '#warning look here'});
    assert.match((await build(files)).text, /^Palette\.cpp:\d+:2: warning: look here/);

    const state = await build({...files, 'Flower.cpp': `${files['Flower.cpp']}\n`});
    assert.deepEqual(await getCompiled(), ['Flower.cpp', 'headers']);
    assert.equal(state.type, 'shown', state.text);
    assert.match(state.text, /^Palette\.cpp:\d+:2: warning: look here/);
});

test('reports a folder without sources', () => checkFails(
    {'Shared/Palette.h': ''}, 'compileError', /^There are no \.cpp, \.cc or \.cxx files\.$/));

test('takes only files in the folder', async () =>
{
    for (const name of ['../View.cpp', 'A/../../View.cpp', '/View.cpp'])
        await checkFails({[name]: ''}, 'loadError', /is not the path of a file in the folder/);
});

test('shows only the last of several folders', async () =>
{
    await page.evaluate('void (states.length = 0)');
    await show(sample);
    await sleep(200);
    await show(withPalette(blue));

    await waitFor(async () =>
        (await getStates()).some(({type}) => ends.includes(type)), 'the last folder');
    await sleep(1000);

    const types = (await getStates()).map(({type}) => type);
    assert.deepEqual(types.filter(type => type !== 'building'), ['shown']);
    await waitForColour(blue);
    await checkIsClean();
});

test('ends all when it is closed', async () =>
{
    await page.evaluate('void (states.length = 0)');
    await show(withColour(red));
    await page.evaluate('view.close()');
    await sleep(300);

    assert.deepEqual(await page.evaluate(
        '({frames: document.querySelectorAll("iframe").length, workers: workers.size})'),
                     {frames: 0, workers: 0});
    assert.equal((await getStates()).some(({type}) => ends.includes(type)), false);
});
