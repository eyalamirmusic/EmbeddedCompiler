// Changes the source of a View on a page in Chrome:
// LiveViewTests.cjs <chrome> <folder of the site to serve> <Views.cpp>

const assert = require('node:assert/strict');
const fs = require('node:fs');
const test = require('node:test');
const {setTimeout: sleep} = require('node:timers/promises');
const {SitePage, waitFor} = require('./SitePage.cjs');

const [chrome, site, views] = process.argv.slice(2);
const demo = fs.readFileSync(views, 'utf8');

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

const show = source => page.evaluate(`void view.show(${JSON.stringify(source)})`);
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
    await page.evaluate('void (states.length = 0)');
    await show(source);
    return waitForEnd();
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

        window.Worker = class extends Worker
        {
            constructor(...args)
            {
                super(...args);
                workers.add(this);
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
