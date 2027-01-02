// The demo's page in Chrome, and what its tests do in it: the layout of EditableProject,
// ProjectPanel and FolderPanel is known only here.

const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const {setTimeout: sleep} = require('node:timers/promises');
const {createInput} = require('../WebWindow/Input.cjs');
const {SitePage, waitFor} = require('../WebViewHost/SitePage.cjs');

const size = {width: 1300, height: 700};
const toolbarHeight = 44;
const sidebarWidth = 260;
const editorShare = 0.55;
const messagesShare = 0.45;
const extraHeight = 40;
const rowHeight = 22;

const red = [255, 0, 0];
const green = [0, 255, 0];
const blue = [0, 0, 255];

// A source that gives the flower one colour, which is then also that of its middle.
const withColour = ([r, g, b]) => `#include "Shared/Palette.h"

eacp::Maths::Vec3 Sample::getColour(float)
{
    return {${r / 255}f, ${g / 255}f, ${b / 255}f};
}
`.replaceAll(/\b([01])f/g, '$1.f');

const readStarter = folder => Object.fromEntries(
    fs.readdirSync(folder, {recursive: true, withFileTypes: true})
        .filter(entry => entry.isFile())
        .map(({parentPath, name}) => path.join(parentPath, name))
        .map(file => [path.relative(folder, file).split(path.sep).join('/'),
                      fs.readFileSync(file, 'utf8')]));

// Given a folder, takeScreenshot() saves there. The script runs in each page before its own.
async function openProjectPage(chrome, site, {screenshots, script} = {})
{
    const page = await SitePage.open(chrome, site);
    const {click, press, pressWithControl, type, setClipboard, copyAll} =
        createInput(() => page.browser);

    // The button above the list, which not every page has.
    let hasExtra = true;

    const getBounds = selector => page.evaluate(`(() =>
    {
        const {left, top, width, height} =
            document.querySelector('${selector}').getBoundingClientRect();
        return {left, top, width, height};
    })()`);

    const clickSave = () => click({x: 50, y: 22});
    const getPanelTop = () => toolbarHeight + (hasExtra ? extraHeight : 0);
    const clickRow = row =>
        click({x: 100, y: getPanelTop() + 72 + (row + 0.5) * rowHeight});
    const clickExtra = () => click({x: 130, y: toolbarHeight + 26});

    // New Project, or the way back to it.
    const clickCreate = () => click({x: 60, y: getPanelTop() + 26});
    const clickOpen = () => click({x: 200, y: getPanelTop() + 26});

    // From the bottom of the window.
    async function clickInForm(x, distance)
    {
        const {height} = await getBounds('#canvas');
        await click({x, y: height - distance});
    }

    const clickName = () => clickInForm(100, 98);
    const clickAdd = () => clickInForm(69, 62);
    const clickDelete = () => clickInForm(191, 62);

    async function clickEditor()
    {
        const {height} = await getBounds('#canvas');
        await click({x: sidebarWidth + 400, y: toolbarHeight + (height - toolbarHeight) / 2});
    }

    async function readEditor()
    {
        await clickEditor();
        return copyAll();
    }

    // With the keyboard wherever it is.
    async function paste(text)
    {
        await setClipboard(text);
        await pressWithControl('KeyA');
        await pressWithControl('KeyV');
    }

    async function replaceAll(text)
    {
        await clickEditor();
        await paste(text);
    }

    async function addFile(name)
    {
        await clickName();
        await paste(name);
        await clickAdd();
    }

    const waitForQuestion = () => waitFor(
        () => page.evaluate('document.querySelector("dialog[open]")?.textContent'),
        'a question');

    // Returns the text of the question.
    async function answer(button)
    {
        const question = await waitForQuestion();
        assert.ok(question.includes(button), `No "${button}" to answer: ${question}`);

        // As a user does, for what then opens a dialog of the browser.
        const {left, top, width, height} = await page.evaluate(`(() =>
        {
            const {left, top, width, height} = [...document.querySelectorAll('dialog button')]
                .find(({textContent}) => textContent === '${button}').getBoundingClientRect();
            return {left, top, width, height};
        })()`);
        await click({x: left + width / 2, y: top + height / 2});
        await waitFor(() => page.evaluate('!document.querySelector("dialog")'), 'the answer');
        return question;
    }

    const hasQuestion = () => page.evaluate('!!document.querySelector("dialog")');

    const getStored = () => page.evaluate(
        'JSON.parse(localStorage.getItem("EmbeddedCompiler.WebDirectoryDemo"))');

    const waitForStored = files => waitFor(
        async () => JSON.stringify(await getStored()) === JSON.stringify(files), 'the files');

    const asksBeforeLeaving = () => page.evaluate(`(() =>
    {
        const event = new Event('beforeunload', {cancelable: true});
        dispatchEvent(event);
        return event.defaultPrevented;
    })()`);

    const capture = async () =>
    {
        const {left: x, top: y, width, height} = await getBounds('#view');
        return page.capture({x, y, width, height});
    };

    const isColour = async colour =>
        JSON.stringify((await capture()).middle) === JSON.stringify(colour);

    const waitForColour = colour => waitFor(() => isColour(colour), `the colour ${colour}`);

    async function checkStays(colour)
    {
        await sleep(300);
        assert.ok(await isColour(colour));
        assert.equal(await page.evaluate('document.querySelectorAll("iframe").length'), 1);
    }

    async function readMessages()
    {
        const {left, top, width, height} = await getBounds('#view');
        await click({x: left + width / 2, y: top + height + 50});
        return copyAll();
    }

    // The view has less room while there are messages below it.
    async function waitForMessages(areShown)
    {
        const canvas = await getBounds('#canvas');
        const room = canvas.height - toolbarHeight;
        const expected = room - (areShown ? Math.round(room * messagesShare) : 0);

        await waitFor(
            async () => Math.abs((await getBounds('#view')).height - expected) < 0.01,
            areShown ? 'messages' : 'no messages');
    }

    async function takeScreenshot(name)
    {
        if (!screenshots)
            return;

        await sleep(500);
        const {data} = await page.browser.send('Page.captureScreenshot');
        fs.writeFileSync(path.join(screenshots, name), Buffer.from(data, 'base64'));
    }

    const waitForView = () => waitFor(
        () => page.evaluate('document.querySelector("iframe")?.style.opacity === "1"'),
        'the view');

    async function openDemo()
    {
        // Else the last page could be taken for the new one.
        await page.evaluate('void document.getElementById("view")?.remove()');
        await page.browser.send('Page.navigate', {url: `${page.server.address}folder/`});
        await waitFor(() => page.evaluate('!!document.getElementById("view")'), 'the window');
        await waitForView();
    }

    try
    {
        await page.browser.send('Browser.grantPermissions', {
            permissions: ['clipboardReadWrite', 'clipboardSanitizedWrite'],
        });
        await page.browser.send('Emulation.setFocusEmulationEnabled', {enabled: true});
        await page.browser.send('Emulation.setDeviceMetricsOverride',
                                {...size, deviceScaleFactor: 1, mobile: false});

        if (script)
        {
            await page.browser.send('Page.enable');
            await page.browser.send('Page.addScriptToEvaluateOnNewDocument', {source: script});
        }

        await openDemo();
    }
    catch (error)
    {
        await page.close();
        throw error;
    }

    return {
        page, press, pressWithControl, type, copyAll, getBounds, clickSave, clickRow,
        clickExtra, clickCreate, clickOpen, clickName, clickDelete, clickEditor, readEditor,
        paste, replaceAll, addFile, waitForQuestion, answer, hasQuestion, getStored,
        waitForStored, asksBeforeLeaving, capture, isColour, waitForColour, checkStays,
        readMessages, waitForMessages, takeScreenshot, openDemo,
        setHasExtra(value) { hasExtra = value; },
    };
}

module.exports = {blue, editorShare, green, openProjectPage, readStarter, red, sidebarWidth,
                  size, waitFor, withColour};
