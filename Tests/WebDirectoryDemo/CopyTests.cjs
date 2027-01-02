// Opens a copy of a folder in the demo's page, as in browsers that cannot edit one:
// CopyTests.cjs <chrome> <folder of the site to serve> <folder of the starter> [folder]

const assert = require('node:assert/strict');
const childProcess = require('node:child_process');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const test = require('node:test');
const {green, openProjectPage, readStarter, red, waitFor, withColour} =
    require('./ProjectPage.cjs');

const [chrome, site, starterFolder, screenshots] = process.argv.slice(2);
const starter = readStarter(starterFolder);
const folder = fs.mkdtempSync(path.join(os.tmpdir(), 'WebDirectoryDemo-'));
const project = path.join(folder, 'My Project');
const downloads = path.join(folder, 'downloads');

let page, demo;

function write(name, text)
{
    const file = path.join(project, name);
    fs.mkdirSync(path.dirname(file), {recursive: true});
    fs.writeFileSync(file, text);
}

async function chooseCopy()
{
    await page.browser.send('Page.setInterceptFileChooserDialog', {enabled: true});
    await demo.clickOpen();
    await waitFor(() => page.evaluate('!!document.querySelector("input[type=file]")'),
                  'the dialog');

    const {root} = await page.browser.send('DOM.getDocument');
    const {nodeId} = await page.browser.send(
        'DOM.querySelector', {nodeId: root.nodeId, selector: 'input[type=file]'});
    await page.browser.send('DOM.setFileInputFiles', {nodeId, files: [project]});
}

const waitForDownload = name => waitFor(() =>
    fs.existsSync(path.join(downloads, name)) && path.join(downloads, name), name);

test.before(async () =>
{
    for (const [name, text] of Object.entries({
        ...starter,
        'Palette.cpp': withColour(red),
        'CMakeLists.txt': 'project(Copied)\n',
        '.hidden.cpp': '#error\n',
        'build/CMakeCache.txt': '',
        'build/deps/library.cpp': '#error\n',
        'CMakeFiles/CompilerId.cpp': '#error\n',
    }))
        write(name, text);

    fs.mkdirSync(downloads);
    demo = await openProjectPage(
        chrome, site, {screenshots, script: 'delete globalThis.showDirectoryPicker;'});
    ({page} = demo);

    // There is no button for a new folder.
    demo.setHasExtra(false);
    await page.browser.send('Browser.setDownloadBehavior',
                            {behavior: 'allow', downloadPath: downloads});
});

test.after(async () =>
{
    await page?.close();
    fs.rmSync(folder, {recursive: true, force: true});
});

test('opens a copy of a folder', async () =>
{
    await demo.takeScreenshot('copy-before.png');
    await chooseCopy();
    await demo.waitForColour(red);
    await demo.waitForMessages(false);
    demo.setHasExtra(true);

    await demo.clickRow(1);
    assert.equal(await demo.copyAll(), withColour(red));
    await demo.clickRow(2);
    assert.equal(await demo.copyAll(), starter['Shared/Palette.h']);
    assert.equal(await demo.asksBeforeLeaving(), false);
});

test('builds the copy, and downloads the one file that changed', async () =>
{
    await demo.clickRow(1);
    await demo.replaceAll(withColour(green));
    await demo.clickSave();
    await demo.waitForColour(green);
    assert.equal(await demo.asksBeforeLeaving(), true);
    await demo.takeScreenshot('copy.png');

    await demo.clickExtra();
    const file = await waitForDownload('Palette.cpp');
    await waitFor(() => fs.readFileSync(file, 'utf8') === withColour(green), 'its text');
    assert.equal(await demo.asksBeforeLeaving(), false);
    assert.equal(fs.readFileSync(path.join(project, 'Palette.cpp'), 'utf8'), withColour(red));
});

test('downloads several files as a zip file', async () =>
{
    const header = `${starter['Shared/Palette.h']}// h\u00e9\n`;
    await demo.clickRow(2);
    await demo.replaceAll(header);
    await demo.addFile('Colours/N\u00e9w.cpp');
    await demo.paste('// new\n');
    await demo.clickExtra();

    const file = await waitForDownload('Changes.zip');
    const read = childProcess.spawnSync('python3', ['-I', '-c', `
import json, sys, zipfile
with zipfile.ZipFile(sys.argv[1]) as file:
    assert file.testzip() is None
    print(json.dumps({name: file.read(name).decode() for name in file.namelist()}))
`, file], {encoding: 'utf8'});
    assert.equal(read.status, 0, read.stderr);
    assert.deepEqual(JSON.parse(read.stdout),
                     {'Colours/N\u00e9w.cpp': '// new\n', 'Shared/Palette.h': header});
});

test('deletes only in the copy, and goes back to the browser\'s project', async () =>
{
    const stored = await demo.getStored();
    await demo.clickRow(0);
    await demo.clickDelete();
    assert.match(await demo.answer('Delete'), /file on your computer stays/);
    assert.equal(await demo.asksBeforeLeaving(), false);
    assert.ok(fs.existsSync(path.join(project, 'Flower.cpp')));

    await demo.clickCreate();
    demo.setHasExtra(false);
    await waitFor(async () => await demo.readEditor() === starter['Flower.cpp'],
                  'the project');
    assert.deepEqual(await demo.getStored(), stored);
    assert.deepEqual(stored, starter);
});
