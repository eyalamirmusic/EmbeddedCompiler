// Shows Views in a frame of a page in Chrome, with a screenshot if there is a path for it:
// HostTests.cjs <chrome> <folder of the site to serve> <folder of the compiler> <Views.cpp>
//     [screenshot.png]

const assert = require('node:assert/strict');
const fs = require('node:fs');
const test = require('node:test');
const {setTimeout: sleep} = require('node:timers/promises');
const {SitePage, waitFor} = require('./SitePage.cjs');
const {ViewCompiler} = require('./ViewCompiler.cjs');

const [chrome, site, compilerFolder, views, screenshot] = process.argv.slice(2);
const compiler = new ViewCompiler(compilerFolder);

let page = null;

// Opens a frame for a side module, which a URL gives it or else a message.
async function open(module, {asAddress = false} = {})
{
    const content = Buffer.from(module).toString('base64');

    await page.evaluate(`(() =>
    {
        const bytes = Uint8Array.from(atob('${content}'), c => c.charCodeAt(0));
        const address = ${asAddress} ? URL.createObjectURL(new Blob([bytes])) : null;
        document.body.replaceChildren();
        document.body.style.margin = 0;

        const frame = document.createElement('iframe');
        frame.id = 'frame';
        frame.style = 'border: 0; display: block; width: 400px; height: 300px';
        frame.src = 'WebViewHost.html' + (address ? '?module=' + encodeURIComponent(address) : '');

        window.removeEventListener('message', window.listener);
        window.messages = [];
        window.listener = ({data, source, origin}) =>
        {
            if (source !== frame.contentWindow || origin !== location.origin
                || data.source !== 'WebViewHost')
                return;

            messages.push([data.type, data.text]);

            if (data.type === 'ready' && !address)
                source.postMessage(
                    {type: 'load', module: bytes.buffer}, origin, [bytes.buffer]);
        };
        window.addEventListener('message', window.listener);
        document.body.append(frame);
    })()`);
}

const getMessages = () => page.evaluate('messages');

// Returns the messages once there is one of the type.
const waitForMessage = type => waitFor(async () =>
{
    const messages = await getMessages();
    const isOver = messages.some(([name]) => name === type || name === 'error');

    return isOver && messages;
}, `the message ${type}`);

async function checkFails(source, text)
{
    await open(await compiler.build(source));
    const messages = await waitForMessage('error');

    assert.equal(messages.at(-1)[0], 'error', JSON.stringify(messages));
    assert.match(messages.at(-1)[1], text);

    return messages.map(([type]) => type);
}

const checkShown = async () =>
    assert.deepEqual(await waitForMessage('shown'), [['ready', ''], ['shown', '']]);

async function checkMoves()
{
    const first = await waitFor(async () =>
    {
        const image = await page.capture();
        return image.colours > 50 && image;
    }, 'the view to be drawn');

    await waitFor(async () => (await page.capture()).data !== first.data, 'the view to move');
    return first;
}

test.before(async () => page = await SitePage.open(chrome, site));
test.after(() => page?.close());

test('shows the demo\'s view', async () =>
{
    await open(await compiler.build(fs.readFileSync(views)));
    await checkShown();

    const {data} = await checkMoves();

    if (screenshot)
        fs.writeFileSync(screenshot, Buffer.from(data, 'base64'));

    await sleep(500);
    assert.deepEqual((await getMessages()).length, 2);
});

test('shows a view from an address', async () =>
{
    await open(await compiler.build(fs.readFileSync(views)), {asAddress: true});
    await checkShown();
    await checkMoves();
});

test('reports what is no module', async () =>
{
    await open(Buffer.from('not a module'));
    const messages = await waitForMessage('error');

    assert.equal(messages.at(-1)[0], 'error');
    assert.match(messages.at(-1)[1], /^the view did not load: .*WebAssembly/);
});

const withFactory = (body, before = '', after = 'EACP_RELOADABLE(makeView)') => `
#include <eacp/Core/Plugins/ReloadableEntry.h>
#include <eacp/GPU/GPU.h>
#include <stdexcept>

using namespace eacp;
${before}
namespace
{
Graphics::View* makeView()
{
    ${body}
}
}

${after}
`;

test('reports a factory of another type', async () =>
    checkFails(withFactory('return nullptr;', '',
                           'static int other() { return makeView() != nullptr; }\n'
                           + 'EACP_RELOADABLE(other)'),
               /^the view has no EACP_RELOADABLE\(\) with a function/));

test('reports a factory that throws', async () =>
    checkFails(withFactory('throw std::runtime_error {"no luck"};'),
               /^the view's factory threw: no luck$/));

test('reports a factory that returns nothing', async () =>
    checkFails(withFactory('return nullptr;'), /^the view's factory returned no view$/));

test('reports a factory that crashes', async () =>
    checkFails(withFactory('__builtin_trap();'), /unreachable/));

test('reports a function that the page does not have', async () =>
    checkFails(withFactory('return missing();', 'eacp::Graphics::View* missing();'),
               /^the view did not load: the page does not have _Z7missingv$/));

const withUpdate = body => withFactory('return new BrokenView;', `
struct BrokenView final : GPU::GPUView
{
    BrokenView() { setContinuous(true); }
    void update(Threads::FrameTime) override
    {
        if (++frames > 3)
        {
            ${body}
        }
    }
    void render(GPU::Frame& frame) override { frame.beginPass({}); }
    int frames = 0;
};
`);

test('reports a crash after the view was shown', async () =>
    assert.deepEqual(await checkFails(withUpdate('__builtin_trap();'), /unreachable/),
                     ['ready', 'shown', 'error']));

test('reports an exception after the view was shown', async () =>
    assert.deepEqual(
        await checkFails(withUpdate('throw std::runtime_error {"too late"};'), /too late/),
        ['ready', 'shown', 'error']));
