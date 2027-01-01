// Edits the project of the demo's page in Chrome, with screenshots if there is a folder for
// them:
// ProjectTests.cjs <chrome> <folder of the site to serve> <folder of the starter> [folder]

const assert = require('node:assert/strict');
const test = require('node:test');
const {setTimeout: sleep} = require('node:timers/promises');
const {blue, editorShare, green, openProjectPage, readStarter, red, sidebarWidth, size,
       waitFor, withColour} = require('./ProjectPage.cjs');

const [chrome, site, starterFolder, screenshots] = process.argv.slice(2);
const starter = readStarter(starterFolder);

let page, press, pressWithControl, type, copyAll, getBounds, clickSave, clickRow, clickCreate,
    clickName, clickDelete, clickEditor, readEditor, paste, replaceAll, addFile, answer,
    getStored, waitForStored, asksBeforeLeaving, capture, isColour, waitForColour, checkStays,
    readMessages, waitForMessages, takeScreenshot, openDemo;

test.before(async () =>
{
    ({page, press, pressWithControl, type, copyAll, getBounds, clickSave, clickRow, clickCreate,
      clickName, clickDelete, clickEditor, readEditor, paste, replaceAll, addFile, answer,
      getStored, waitForStored, asksBeforeLeaving, capture, isColour, waitForColour, checkStays,
      readMessages, waitForMessages, takeScreenshot, openDemo} =
         await openProjectPage(chrome, site, {screenshots}));
});

test.after(() => page?.close());

test('starts with a new project and its view', async () =>
{
    assert.equal(await page.evaluate('document.title'), 'EmbeddedCompiler: live project');
    assert.deepEqual(await getStored(), starter);
    await waitForMessages(false);

    const {left, width} = await getBounds('#view');
    const room = size.width - sidebarWidth;
    assert.equal(left, sidebarWidth + Math.round(room * editorShare));
    assert.equal(left + width, size.width);

    const first = await capture();
    assert.ok(first.colours > 50, `${first.colours}`);
    await takeScreenshot('start.png');

    // The editor has the keyboard.
    assert.equal(await copyAll(), starter['Flower.cpp']);
    assert.equal(await asksBeforeLeaving(), false);
});

test('builds an edited file once it is saved', async () =>
{
    await clickRow(1);
    assert.equal(await copyAll(), starter['Palette.cpp']);

    await paste(withColour(red));
    await sleep(500);
    assert.equal(await isColour(red), false);
    assert.deepEqual(await getStored(), starter);
    assert.equal(await asksBeforeLeaving(), true);

    await pressWithControl('KeyS');
    await waitForColour(red);
    await waitForStored({...starter, 'Palette.cpp': withColour(red)});
    assert.equal(await asksBeforeLeaving(), false);
});

test('keeps the unsaved text of each file, and saves all', async () =>
{
    const flower = `${starter['Flower.cpp']}// edited\n`;
    const header = starter['Shared/Palette.h'].replace('petals = 7', 'petals = 3');

    await replaceAll(withColour(green));
    await clickRow(0);
    await replaceAll(flower);
    await clickRow(2);
    assert.equal(await readEditor(), starter['Shared/Palette.h']);
    await paste(header);
    await takeScreenshot('unsaved.png');

    await clickRow(1);
    assert.equal(await readEditor(), withColour(green));
    await clickRow(0);
    assert.equal(await readEditor(), flower);

    await clickSave();
    await waitForColour(green);
    await waitForStored(
        {'Flower.cpp': flower, 'Palette.cpp': withColour(green), 'Shared/Palette.h': header});
});

test('keeps what was saved when the page is loaded again', async () =>
{
    const stored = await getStored();
    await openDemo();
    await waitForColour(green);
    assert.deepEqual(await getStored(), stored);
    assert.equal(await readEditor(), stored['Flower.cpp']);
});

test('keeps the view above an error, and recovers', async () =>
{
    await clickRow(1);
    await replaceAll(withColour(red).replace('return', 'retrun'));
    await pressWithControl('KeyS');
    await waitForMessages(true);
    await checkStays(green);
    await takeScreenshot('error.png');
    assert.match(await readMessages(), /^Palette\.cpp:\d+:\d+: error: /);

    await replaceAll(withColour(blue));
    await pressWithControl('KeyS');
    await waitForColour(blue);
    await waitForMessages(false);
});

test('names a header in a folder', async () =>
{
    const {'Shared/Palette.h': header} = await getStored();

    await clickRow(2);
    await replaceAll(header.replace('constexpr', 'constxpr'));
    await pressWithControl('KeyS');
    await waitForMessages(true);
    assert.match(await readMessages(), /^Shared\/Palette\.h:\d+:\d+: error: /m);

    await replaceAll(header);
    await pressWithControl('KeyS');
    await waitForMessages(false);
    await checkStays(blue);
});

test('adds a file, which has the keyboard', async () =>
{
    const stored = await getStored();
    await clickRow(1);

    // In the order of the names: Colours/Red.cpp, Flower.cpp, Palette.cpp, ...
    await addFile('Colours/Red.cpp');
    await waitForStored({'Colours/Red.cpp': '', ...stored});
    await paste(withColour(red));
    assert.equal(await copyAll(), withColour(red));

    await clickRow(2);
    await replaceAll('// The colour is in Colours/Red.cpp\n');
    await pressWithControl('KeyS');
    await waitForColour(red);
    await waitForMessages(false);
    assert.equal((await getStored())['Colours/Red.cpp'], withColour(red));
});

test('refuses a path that is not one of a new file', async () =>
{
    const stored = await getStored();

    for (const name of ['', '/Red.cpp', '../Red.cpp', 'Shared/../Red.cpp', 'Shared//Palette.h',
                        './Flower.cpp', 'Shared/', 'Flower.cpp', 'Shared', 'Flower.cpp/Red.cpp'])
    {
        await clickName();
        await pressWithControl('KeyA');
        await press('Backspace');

        if (name !== '')
            await paste(name);

        await press('Enter', {text: '\r'});
        await sleep(50);
        assert.deepEqual(await getStored(), stored, name);
    }

    await takeScreenshot('refused.png');
    await checkStays(red);
});

test('adds with the keyboard, and deletes after a question', async () =>
{
    const stored = await getStored();

    await clickName();
    await pressWithControl('KeyA');
    await type('notes');
    await press('Enter', {text: '\r'});
    await waitForStored({...stored, notes: ''});

    await clickDelete();
    await answer('Cancel');
    assert.deepEqual(await getStored(), {...stored, notes: ''});

    await clickDelete();
    await answer('Delete');
    await waitForStored(stored);

    // The one that makes the view is edited next.
    assert.equal(await readEditor(), stored['Flower.cpp']);

    // Without a definition of the colour.
    await clickRow(0);
    await clickDelete();
    await answer('Delete');
    await waitForMessages(true);
    assert.match(await readMessages(), /getColour/);
    await checkStays(red);
});

test('replaces all with a new project after a question', async () =>
{
    const stored = await getStored();

    await clickCreate();
    await takeScreenshot('question.png');
    await answer('Cancel');
    assert.deepEqual(await getStored(), stored);

    await clickCreate();
    await answer('New Project');
    await waitForStored(starter);
    await waitForMessages(false);
    assert.equal(await readEditor(), starter['Flower.cpp']);
    assert.equal(await isColour(red), false);
});

test('has nothing to edit once all files are deleted', async () =>
{
    for (const _ of Object.keys(starter))
    {
        await clickDelete();
        await answer('Delete');
    }

    await waitForStored({});
    await waitForMessages(true);
    assert.match(await readMessages(), /There are no \.cpp/);

    await clickEditor();
    await type('x');
    await clickDelete();
    await sleep(200);
    assert.equal(await page.evaluate('!document.querySelector("dialog")'), true);

    await clickCreate();
    await answer('New Project');
    await waitForStored(starter);
    await waitForMessages(false);
});

test('starts again when what is stored is not a project', async () =>
{
    for (const text of ['{"Flower.cpp"', '[]', '{"Flower.cpp": 1}'])
    {
        await page.evaluate(`localStorage.setItem(
            'EmbeddedCompiler.WebDirectoryDemo', ${JSON.stringify(text)})`);
        await openDemo();
        assert.deepEqual(await getStored(), starter);
    }
});

test('works without storage', async () =>
{
    await page.evaluate('localStorage.clear()');
    await page.browser.send('Page.enable');

    const {identifier} = await page.browser.send('Page.addScriptToEvaluateOnNewDocument', {
        source: `Object.defineProperty(window, 'localStorage', {
            get() { throw new DOMException('Access is denied', 'SecurityError'); }});`,
    });

    await openDemo();
    await clickRow(1);
    await replaceAll(withColour(green));
    await pressWithControl('KeyS');
    await waitForColour(green);
    assert.equal(await asksBeforeLeaving(), true);
    await takeScreenshot('not-kept.png');

    await page.browser.send('Page.removeScriptToEvaluateOnNewDocument', {identifier});
    await page.evaluate('void (onbeforeunload = null)');
    await openDemo();
    assert.deepEqual(await getStored(), starter);
});

test('links to the other pages, which link back', async () =>
{
    const follow = async text =>
    {
        const url = await page.evaluate(
            `[...document.links].find(link => link.textContent === '${text}').href`);
        await page.browser.send('Page.navigate', {url});
        await waitFor(() => page.evaluate(
            `document.readyState === "complete" && location.href === '${url}'`), 'the page');
        return url.slice(page.server.address.length);
    };

    assert.equal(await follow('Live view'), 'views/');
    assert.equal(await follow('Live project'), 'folder/');
    assert.equal(await follow('Compiler'), '');
    assert.equal(await follow('Live project'), 'folder/');
});
