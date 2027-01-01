// Edits the View of the demo's page in Chrome, with screenshots of a View and of an error
// if there is a folder for them:
// DemoTests.cjs <chrome> <folder of the site to serve> <Views.cpp> [folder]

const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const test = require('node:test');
const {setTimeout: sleep} = require('node:timers/promises');
const {createInput, modifiers} = require('../WebWindow/Input.cjs');
const {SitePage, waitFor} = require('../WebViewHost/SitePage.cjs');

const [chrome, site, views, screenshots] = process.argv.slice(2);
const demo = fs.readFileSync(views, 'utf8');

// The layout of LiveViewDemo.
const toolbarHeight = 44;
const editorShare = 0.55;
const messagesShare = 0.45;

const red = [255, 0, 0];
const green = [0, 255, 0];
const blue = [0, 0, 255];

// Returns a View of one colour, and of another after a click.
const withColour = ([r, g, b], {clicked = [r, g, b], update = ''} = {}) => `
#include <eacp/Core/Plugins/ReloadableEntry.h>
#include <eacp/GPU/GPU.h>

using namespace eacp;

namespace
{
struct ColourView final : GPU::GPUView
{
    ColourView()
    {
        setHandlesMouseEvents(true);
        setContinuous(true);
    }

    void mouseDown(const Graphics::MouseEvent&) override
    {
        colour = {${clicked[0] / 255}, ${clicked[1] / 255}, ${clicked[2] / 255}};
    }

    void update(Threads::FrameTime) override { ${update} }

    void render(GPU::Frame& frame) override { frame.beginPass({.clearColor = colour}); }

    Graphics::Color colour {${r / 255}, ${g / 255}, ${b / 255}};
    int frames = 0;
};

Graphics::View* makeView() { return new ColourView; }
}

EACP_RELOADABLE(makeView)
`;

let page = null;

const {click, press, pressWithControl, type, setClipboard, copyAll} =
    createInput(() => page.browser);

const getBounds = selector => page.evaluate(`(() =>
{
    const {left, top, width, height} =
        document.querySelector('${selector}').getBoundingClientRect();
    return {left, top, width, height};
})()`);

const getMiddle = ({left, top, width, height}) => ({x: left + width / 2, y: top + height / 2});

// Where the View belongs, below the toolbar and beside the editor.
async function getPane({hasMessages = false} = {})
{
    const {left, top, width, height} = await getBounds('#canvas');
    const editorWidth = Math.round(width * editorShare);
    const room = height - toolbarHeight;

    return {
        left: left + editorWidth,
        top: top + toolbarHeight,
        width: width - editorWidth,
        height: room - (hasMessages ? Math.round(room * messagesShare) : 0),
    };
}

async function isPlaced(pane)
{
    const bounds = await getBounds('#view');
    return Object.keys(pane).every(name => Math.abs(bounds[name] - pane[name]) < 0.01);
}

async function waitForPlace(options)
{
    try
    {
        await waitFor(async () => isPlaced(await getPane(options)), 'the view to be in its place');
    }
    catch (error)
    {
        throw new Error(`${error.message}: ${JSON.stringify(await getBounds('#view'))} is not `
                        + JSON.stringify(await getPane(options)));
    }
}

const isColour = async colour =>
{
    const {left: x, top: y, width, height} = await getBounds('#view');
    const {middle} = await page.capture({x, y, width, height});
    return JSON.stringify(middle) === JSON.stringify(colour);
};

const waitForColour = colour => waitFor(() => isColour(colour), `the colour ${colour}`);

async function replaceAll(text)
{
    const {left, top, width, height} = await getBounds('#canvas');
    await click({x: left + width * 0.4, y: top + height / 2});
    await setClipboard(text);
    await pressWithControl('KeyA');
    await pressWithControl('KeyV');
}

async function save(text)
{
    await replaceAll(text);
    await pressWithControl('KeyS');
}

// Below the View, or in its place if there has been none.
async function readMessages({hasView = true} = {})
{
    const pane = await getPane({hasMessages: hasView});
    const {y} = getMiddle(pane);
    await click({x: getMiddle(pane).x, y: hasView ? y + pane.height : y});
    return copyAll();
}

const waitForMessages = (pattern, options) =>
    waitFor(async () => pattern.test(await readMessages(options)), `${pattern}`);

async function checkStays(colour)
{
    await sleep(300);
    assert.ok(await isColour(colour));
    assert.equal(await page.evaluate('document.querySelectorAll("iframe").length'), 1);
}

async function takeScreenshot(name)
{
    if (!screenshots)
        return;

    await sleep(500);
    const {data} = await page.browser.send('Page.captureScreenshot');
    fs.writeFileSync(path.join(screenshots, name), Buffer.from(data, 'base64'));
}

const setSize = (width, height, deviceScaleFactor = 1) => page.browser.send(
    'Emulation.setDeviceMetricsOverride', {width, height, deviceScaleFactor, mobile: false});

async function openDemo()
{
    await page.browser.send('Page.navigate', {url: `${page.server.address}views/`});
    await waitFor(() => page.evaluate('!!document.getElementById("view")'), 'the window');
}

const waitForView = () => waitFor(
    () => page.evaluate('document.querySelector("iframe")?.style.opacity === "1"'), 'the view');

test.before(async () =>
{
    page = await SitePage.open(chrome, site);
    await page.browser.send('Browser.grantPermissions', {
        permissions: ['clipboardReadWrite', 'clipboardSanitizedWrite'],
    });
    await page.browser.send('Emulation.setFocusEmulationEnabled', {enabled: true});
    await setSize(1200, 700);
    await openDemo();
});

test.after(() => page?.close());

test('starts with the view of the source that it shows', async () =>
{
    await waitForView();
    await waitForPlace();
    assert.equal(await page.evaluate('document.title'), 'EmbeddedCompiler: live view');
    assert.equal(await page.evaluate('document.getElementById("status").textContent'),
                 'EmbeddedCompiler: live view running');

    const {left: x, top: y, width, height} = await getPane();
    const first = await page.capture({x, y, width, height});
    assert.ok(first.colours > 50, `${first.colours}`);
    await waitFor(async () => (await page.capture({x, y, width, height})).data !== first.data,
                  'the view to move');
    await takeScreenshot('view.png');

    // The editor has the keyboard.
    assert.equal(await copyAll(), demo);
});

test('shows an edited source once it is saved', async () =>
{
    await page.evaluate(`void addEventListener(
        'keydown', event => window.isPrevented = event.defaultPrevented)`);

    await replaceAll(withColour(green).replace(/View\)\s*$/, ''));
    await type('View');
    await press('Digit0', {text: ')'});
    await sleep(500);
    assert.equal(await isColour(green), false);

    await pressWithControl('KeyS');
    assert.equal(await page.evaluate('isPrevented'), true);
    await waitForColour(green);
});

test('takes the other shortcuts and the button for a build', async () =>
{
    await replaceAll(withColour(red));
    await press('KeyS', {held: modifiers.command});
    await waitForColour(red);

    await replaceAll(withColour(blue));
    await pressWithControl('KeyB');
    await waitForColour(blue);

    // With the keyboard in neither the window nor the view.
    await replaceAll(withColour(red));
    await page.evaluate('document.activeElement.blur()');
    await pressWithControl('KeyS');
    await waitForColour(red);

    await replaceAll(withColour(green));
    const {left, top} = await getBounds('#canvas');
    await click({x: left + 50, y: top + 22});
    await waitForColour(green);
});

test('keeps the view above an error, and recovers', async () =>
{
    await save(withColour(red).replace('new ColourView', 'missing'));
    await waitForPlace({hasMessages: true});
    await checkStays(green);
    assert.match(await readMessages(),
                 /^View\.cpp:\d+:\d+: error: use of undeclared identifier 'missing'\n/);

    await save(withColour(blue));
    await waitForColour(blue);
    await waitForPlace();
});

test('shows the error of a view that does not load', async () =>
{
    await save(withColour(red).replace('new ColourView', 'nullptr'));
    await waitForMessages(/^the view's factory returned no view$/);
    await checkStays(blue);
});

test('shows warnings below the view', async () =>
{
    await save(`#warning look here\n${withColour(green)}`);
    await waitForColour(green);
    await waitForPlace({hasMessages: true});
    assert.match(await readMessages(), /warning: look here/);
});

test('saves with the keyboard in the view, which also gets the mouse', async () =>
{
    await save(withColour(red, {clicked: blue}));
    await waitForColour(red);
    await waitForPlace();
    await click(getMiddle(await getPane()));
    await waitForColour(blue);

    // The next view has the keyboard, too.
    for (let index = 0; index < 2; ++index)
    {
        assert.equal(await page.evaluate('document.activeElement.tagName'), 'IFRAME');
        await page.evaluate('void (window.lastFrame = document.activeElement)');
        await pressWithControl('KeyS');
        await waitFor(() => page.evaluate('!lastFrame.isConnected'), 'the next view');
        await waitForColour(red);
    }

    // Returns whether the browser may still do what it does for a key.
    const passes = (key, held) => page.evaluate(`(() =>
    {
        const {KeyboardEvent, document: {body}} = document.activeElement.contentWindow;
        return body.dispatchEvent(new KeyboardEvent('keydown', {
            key: '${key}', bubbles: true, cancelable: true, ...${JSON.stringify(held)}}));
    })()`);

    assert.equal(await passes('s', {ctrlKey: true, repeat: true}), false);
    assert.equal(await passes('s', {}), true);
    assert.equal(await passes('s', {ctrlKey: true, altKey: true}), true);
    assert.equal(await passes('f', {ctrlKey: true}), true);
});

test('follows the size of the page and its pixels', async () =>
{
    for (const [width, height, scale] of [[800, 500, 1], [1001, 633, 2], [1200, 700, 1.5]])
    {
        await setSize(width, height, scale);
        await waitFor(async () => (await getBounds('#canvas')).width === width, 'the size');
        await waitForPlace();

        const pane = await getPane();
        await waitFor(async () =>
        {
            const pixels = await page.evaluate(`Math.max(...[...document
                .querySelector('iframe').contentDocument.querySelectorAll('canvas')]
                .map(({width}) => width))`);
            return Math.abs(pixels - pane.width * scale) <= 1;
        }, `the view to have ${scale} pixels for each point`);
    }

    await setSize(1200, 700);
});

test('shows that a view has failed, and then another one', async () =>
{
    await save(withColour(green, {update: 'if (++frames > 60) __builtin_trap();'}));
    await waitForPlace({hasMessages: true});
    assert.match(await readMessages(), /unreachable/);

    await click(getMiddle(await getPane({hasMessages: true})));
    await save(withColour(blue));
    await waitForColour(blue);
    await waitForPlace();
});

test('cancels a build', async () =>
{
    await replaceAll(withColour(red));
    await pressWithControl('KeyS');
    const {left, top} = await getBounds('#canvas');
    await click({x: left + 142, y: top + 22});
    await sleep(2000);
    await checkStays(blue);

    await pressWithControl('KeyS');
    await waitForColour(red);
});

test('gives an error all of the room while there is no view', async () =>
{
    await openDemo();
    await save('int value = missing;\n');
    await waitForMessages(/^View\.cpp:1:13: error: .+ 'missing'\n/, {hasView: false});
    await waitForPlace();
    assert.equal(await page.evaluate('document.querySelectorAll("iframe").length'), 0);

    await save(withColour(green));
    await waitForColour(green);
});

test('links to the window, which links back', async () =>
{
    const follow = async text =>
    {
        const url = await page.evaluate(
            `[...document.links].find(link => link.textContent === '${text}').href`);
        await page.browser.send('Page.navigate', {url});
        await waitFor(() => page.evaluate(
            'document.readyState === "complete" && document.links.length === 3'), 'the page');
        return url;
    };

    assert.equal(await follow('Compiler'), page.server.address);
    assert.equal(await page.evaluate('document.title'), 'EmbeddedCompiler');
    assert.equal(await follow('Live view'), `${page.server.address}views/`);
});

test('has a readable error below the demo', async () =>
{
    await openDemo();
    await waitForView();
    await save(demo.replace('sin(radius', 'sine(radius'));
    await waitForPlace({hasMessages: true});

    // To the line with the error.
    for (const deltaY of [-100_000, 400])
        await page.browser.send('Input.dispatchMouseEvent', {
            type: 'mouseWheel', x: 300, y: 300, deltaX: 0, deltaY});

    await takeScreenshot('error.png');
    assert.match(await readMessages(), /identifier 'sine'/);
});
