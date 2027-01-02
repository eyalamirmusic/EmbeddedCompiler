// Opens, edits and makes folders in the demo's page, with screenshots if there is a folder
// for them:
// FolderTests.cjs <chrome> <folder of the site to serve> <folder of the starter> [folder]
//
// The folders are in the browser's private file system, which has the same handles as those
// on the disk. They take the place of the dialog that asks for a folder, which a test cannot
// use, as it cannot the questions about permission.

const assert = require('node:assert/strict');
const test = require('node:test');
const {setTimeout: sleep} = require('node:timers/promises');
const {blue, green, openProjectPage, readStarter, red, waitFor, withColour} =
    require('./ProjectPage.cjs');

const [chrome, site, starterFolder, screenshots] = process.argv.slice(2);
const starter = readStarter(starterFolder);

const script = `
globalThis.asked = [];
globalThis.chosen = null;

globalThis.showDirectoryPicker = async ({mode}) =>
{
    asked.push({mode, isAfterClick: navigator.userActivation.isActive});

    if (chosen === null)
        throw new DOMException('The user aborted a request.', 'AbortError');

    return (await navigator.storage.getDirectory()).getDirectoryHandle(chosen);
};

globalThis.permission = 'granted';
globalThis.queryPermission = async () => permission;
FileSystemHandle.prototype.queryPermission = queryPermission;
FileSystemHandle.prototype.requestPermission = async () => permission;

globalThis.find = async (path, create = false) =>
{
    const names = path.split('/');
    const name = names.pop();
    let folder = await navigator.storage.getDirectory();

    for (const part of names)
        folder = await folder.getDirectoryHandle(part, {create});

    return [folder, name];
};

globalThis.write = async (path, content) =>
{
    const [folder, name] = await find(path, true);
    const stream = await (await folder.getFileHandle(name, {create: true})).createWritable();
    await stream.write(content);
    await stream.close();
};

globalThis.remove = async path =>
{
    const [folder, name] = await find(path);
    await folder.removeEntry(name, {recursive: true});
};

globalThis.list = async (folder, prefix = '', files = {}) =>
{
    for await (const entry of folder.values())
        if (entry.kind === 'directory')
            await list(entry, prefix + entry.name + '/', files);
        else
        {
            // The page can write or remove it at the same time. Then it is not read.
            const file = await entry.getFile().catch(() => null);
            const text = await file?.text().catch(() => null);

            if (typeof text === 'string')
                files[prefix + entry.name] = {text, time: file.lastModified};
        }

    return files;
};

// Any use of folderAccess has the rules.
globalThis.scan = async (name, rules) => new Promise(async resolve =>
{
    chosen = name;
    folderAccess.open({id: -1, rules: {...folderRules, ...rules}}, resolve);
});

addEventListener('DOMContentLoaded', () =>
{
    // The frame of the view has no such thing.
    if (!globalThis.folderAccess)
        return;

    const {open, watch} = folderAccess;
    folderAccess.open = (request, answer) =>
    {
        globalThis.folderRules ??= request.rules;
        open(request, answer);
    };

    globalThis.noticed = 0;
    folderAccess.watch = ({folder}, answer) =>
    {
        globalThis.watched = folder;
        return watch({folder}, content =>
        {
            answer(content);
            ++noticed;
        });
    };
});

// The page looks for changes of others once a second, which is before or after what a test
// does next, as the computer is slow or fast. A test that needs one of them holds it up.
globalThis.stopLooking = async () =>
{
    Object.defineProperty(document, 'hidden', {value: true, configurable: true});

    // Saving nothing waits for a look that has begun.
    await new Promise(resolve => folderAccess.save({folder: watched, changes: []}, resolve));
};

globalThis.original = FileSystemFileHandle.prototype.createWritable;

globalThis.undoChanges = () =>
{
    delete document.hidden;
    permission = 'granted';
    FileSystemHandle.prototype.queryPermission = queryPermission;
    FileSystemFileHandle.prototype.createWritable = original;
};
`;

let page, demo;

const run = expression => page.evaluate(`(async () => { ${expression} })()`);
const write = (path, text) =>
    run(`await write(${JSON.stringify(path)}, ${JSON.stringify(text)})`);
const remove = path => run(`await remove(${JSON.stringify(path)})`);

// The text and the time of each file, sorted.
async function read(folder)
{
    const files = await run(`return list(await (await navigator.storage.getDirectory())
        .getDirectoryHandle('${folder}'))`);
    return Object.fromEntries(Object.entries(files).sort(([a], [b]) => a < b ? -1 : 1));
}

const readTexts = async folder => Object.fromEntries(
    Object.entries(await read(folder)).map(([path, {text}]) => [path, text]));

const waitForText = (path, text) =>
{
    const [, folder, file] = path.match(/^([^/]+)\/(.*)$/);
    return waitFor(async () => (await readTexts(folder))[file] === text, path);
};

async function makeFolder(name, files)
{
    await run(`await (await navigator.storage.getDirectory())
        .getDirectoryHandle('${name}', {create: true})`);

    for (const [path, text] of Object.entries(files))
        await write(`${name}/${path}`, text);
}

const stopLooking = () => run('await stopLooking()');
const lookAgain = () => run('delete document.hidden');

// Until the page has shown what another program changed in the folder, all of it at once.
async function waitUntilNoticed(change)
{
    await stopLooking();
    const before = await page.evaluate('noticed');
    await change();
    await lookAgain();
    await waitFor(() => page.evaluate(`noticed > ${before}`), 'the change to be noticed');
}

const choose = name => run(`asked = []; chosen = ${JSON.stringify(name)}`);

const waitForPicker = () => waitFor(() => page.evaluate('asked.length > 0'), 'the dialog');

// Waits until the editor has the text of the file that makes the view.
async function openFolder(name, first = starter['Flower.cpp'])
{
    await choose(name);
    await demo.clickOpen();
    await waitForPicker();
    await waitFor(async () => await demo.readEditor() === first, 'the folder');
}

// Back to the project of the browser.
async function closeFolder()
{
    await demo.clickCreate();

    if (await demo.asksBeforeLeaving())
        await demo.answer('Lose Changes');

    await waitFor(async () => await demo.readEditor() === starter['Flower.cpp'],
                  'the project');
}

test.before(async () =>
{
    demo = await openProjectPage(chrome, site, {screenshots, script});
    ({page} = demo);
});

// For the next one, also when this one has failed.
test.afterEach(() => page.evaluate('undoChanges()'));

test.after(() => page?.close());

test('opens a folder after a click, and builds it', async () =>
{
    await makeFolder('Red', {
        ...starter,
        'Flower.cpp': `${starter['Flower.cpp']}// on the disk\n`,
        'Palette.cpp': withColour(red),
        'CMakeLists.txt': 'project(Red)\n',
        'build/CMakeCache.txt': '',
        'build/generated.cpp': '#error not to be built\n',
    });
    const before = await read('Red');
    const stored = await demo.getStored();

    await openFolder('Red', before['Flower.cpp'].text);
    assert.deepEqual(await page.evaluate('asked'), [{mode: 'read', isAfterClick: true}]);
    await demo.waitForColour(red);
    await demo.waitForMessages(false);
    await demo.takeScreenshot('folder.png');

    // Flower.cpp, Palette.cpp and the header.
    await demo.clickRow(1);
    assert.equal(await demo.copyAll(), withColour(red));
    await demo.clickRow(2);
    assert.equal(await demo.copyAll(), starter['Shared/Palette.h']);

    assert.deepEqual(await read('Red'), before);
    assert.deepEqual(await demo.getStored(), stored);
    assert.equal(await demo.asksBeforeLeaving(), false);
});

test('saves only the file that was edited', async () =>
{
    const before = await read('Red');

    await demo.clickRow(1);
    await demo.replaceAll(withColour(green));
    assert.equal(await demo.asksBeforeLeaving(), true);
    await demo.pressWithControl('KeyS');
    await demo.waitForColour(green);
    await waitForText('Red/Palette.cpp', withColour(green));
    await waitFor(async () => !await demo.asksBeforeLeaving(), 'the save');

    const {'Palette.cpp': edited, ...others} = await read('Red');
    const {'Palette.cpp': old, ...othersBefore} = before;
    assert.deepEqual(others, othersBefore);
    assert.notEqual(edited.time, old.time);

    // Its own save is no change of others.
    await sleep(1500);
    assert.equal(await demo.readEditor(), withColour(green));
});

test('keeps the characters that end lines and begin the file', async () =>
{
    const header = `\ufeff${starter['Shared/Palette.h'].replaceAll('\n', '\r\n')}`;
    await waitUntilNoticed(() => write('Red/Shared/Palette.h', header));

    await demo.clickRow(2);

    // Below the last line.
    await demo.clickEditor();
    await demo.type('x');
    await demo.pressWithControl('KeyS');
    await waitFor(async () => !await demo.asksBeforeLeaving(), 'the save');

    // text() of a file leaves the mark out.
    assert.equal(await run(`const [folder, name] = await find('Red/Shared/Palette.h');
        const file = await (await folder.getFileHandle(name)).getFile();
        return new TextDecoder('utf-8', {ignoreBOM: true}).decode(await file.arrayBuffer())`),
                 header.replace(/\r\n$/, 'x\r\n'));
    await write('Red/Shared/Palette.h', starter['Shared/Palette.h']);
});

test('builds what another program changes, adds and removes', async () =>
{
    await demo.clickRow(1);
    await write('Red/Palette.cpp', withColour(blue));
    await demo.waitForColour(blue);
    assert.equal(await demo.readEditor(), withColour(blue));

    await write('Red/Another.cpp', withColour(red));
    await remove('Red/Palette.cpp');
    await demo.waitForColour(red);
    await demo.clickRow(0);
    assert.equal(await demo.copyAll(), withColour(red));

    await remove('Red/Another.cpp');
    await write('Red/Palette.cpp', withColour(green));
    await demo.waitForColour(green);
    assert.equal(await demo.asksBeforeLeaving(), false);
});

test('keeps unsaved text, and overwrites a changed file only the second time', async () =>
{
    const mine = `${withColour(red)}// mine\n`;
    const theirs = `${withColour(blue)}// theirs\n`;

    await demo.clickRow(1);
    await demo.replaceAll(mine);

    // Before the change is noticed.
    await stopLooking();
    await run(`await write('Red/Palette.cpp', ${JSON.stringify(theirs)}); canvas.focus()`);
    await demo.pressWithControl('KeyS');

    // This also waits for the save.
    await stopLooking();
    await lookAgain();
    await sleep(1500);
    assert.equal((await readTexts('Red'))['Palette.cpp'], theirs);
    assert.equal(await demo.readEditor(), mine);
    assert.equal(await demo.asksBeforeLeaving(), true);
    await demo.takeScreenshot('conflict.png');

    await demo.clickSave();
    await waitForText('Red/Palette.cpp', mine);
    await demo.waitForColour(red);
    await waitFor(async () => !await demo.asksBeforeLeaving(), 'the save');

    // One that is noticed first has its message before the first save.
    await demo.replaceAll(withColour(green));
    await write('Red/Palette.cpp', theirs);
    await demo.waitForColour(blue);
    assert.equal(await demo.readEditor(), withColour(green));
    await demo.takeScreenshot('noticed.png');
    await demo.clickSave();
    await waitForText('Red/Palette.cpp', withColour(green));
    await demo.waitForColour(green);
});

test('does not overwrite what it notices while a save waits for another', async context =>
{
    const before = await readTexts('Red');
    context.after(() => write('Red/Flower.cpp', before['Flower.cpp']));

    const theirs = `${withColour(blue)}// theirs\n`;

    // The browser asks the user, who takes a while.
    await page.evaluate(`void (FileSystemHandle.prototype.queryPermission = () =>
        new Promise(resolve => globalThis.grant = () => resolve('granted')))`);
    await demo.clickRow(0);
    await demo.replaceAll(`${before['Flower.cpp']}// mine\n`);
    await demo.pressWithControl('KeyS');
    await waitFor(() => page.evaluate('!!globalThis.grant'), 'the save');

    await demo.clickRow(1);
    await demo.replaceAll(withColour(red));
    await demo.pressWithControl('KeyS');

    const noticed = await page.evaluate('noticed');
    await write('Red/Palette.cpp', theirs);
    await waitFor(() => page.evaluate(`noticed > ${noticed}`), 'the change to be noticed');
    await page.evaluate('undoChanges(), grant()');
    await waitForText('Red/Flower.cpp', `${before['Flower.cpp']}// mine\n`);

    // After the first of these the save has ended, and after the second one that it began.
    await stopLooking();
    await stopLooking();
    await lookAgain();
    await demo.takeScreenshot('waiting-save.png');
    assert.equal((await readTexts('Red'))['Palette.cpp'], theirs);
    assert.equal(await demo.readEditor(), withColour(red));

    await demo.clickSave();
    await waitForText('Red/Palette.cpp', withColour(red));
    await demo.clickRow(0);
    await demo.replaceAll(before['Flower.cpp']);
    await demo.clickSave();
    await waitForText('Red/Flower.cpp', before['Flower.cpp']);
    await waitFor(async () => !await demo.asksBeforeLeaving(), 'the save');
});

test('writes a file again that was deleted under unsaved text', async () =>
{
    await demo.clickRow(1);
    await demo.replaceAll(withColour(blue));
    await remove('Red/Palette.cpp');
    await demo.waitForMessages(true);
    assert.equal(await demo.readEditor(), withColour(blue));
    await demo.clickSave();
    await waitForText('Red/Palette.cpp', withColour(blue));
    await demo.waitForColour(blue);
    await demo.waitForMessages(false);
});

test('adds and deletes files in the folder', async () =>
{
    const before = await readTexts('Red');

    await demo.addFile('Colours/Red.cpp');
    await waitForText('Red/Colours/Red.cpp', '');

    // These would not be listed, or are there already.
    for (const name of ['CMakeLists.txt', '.Hidden.cpp', 'CMakeFiles/New.cpp', 'Flower.cpp'])
        await demo.addFile(name);

    await sleep(300);
    assert.deepEqual(await readTexts('Red'), {'Colours/Red.cpp': '', ...before});

    await demo.clickRow(0);
    await demo.clickDelete();
    assert.match(await demo.answer('Delete'), /folder on your computer/);
    await waitFor(async () =>
        JSON.stringify(await readTexts('Red')) === JSON.stringify(before), 'the folder');
});

test('takes the text of a file that is there when it adds one', async () =>
{
    // Before it is noticed, as it would be listed then.
    await stopLooking();
    await run(`await write('Red/Late.h', '// was there'); canvas.focus()`);
    await demo.addFile('Late.h');
    await waitFor(async () => await demo.readEditor() === '// was there', 'the text');
    await lookAgain();
    await sleep(1200);
    assert.equal((await readTexts('Red'))['Late.h'], '// was there');
});

test('does not add a file that it has noticed already', async () =>
{
    await waitUntilNoticed(() => write('Red/Noticed.h', '// noticed'));
    await demo.addFile('Noticed.h');
    await demo.takeScreenshot('noticed-file.png');

    // Still the file of the last test.
    assert.equal(await demo.readEditor(), '// was there');
    assert.equal(await demo.asksBeforeLeaving(), false);
    assert.equal((await readTexts('Red'))['Noticed.h'], '// noticed');
    await waitUntilNoticed(() => remove('Red/Noticed.h'));
});

test('keeps a file that changed before it was to be deleted', async context =>
{
    // The next tests click on the rows of the other files.
    context.after(() => run(`await remove('Red/Late.h').catch(() => {})`));

    await waitFor(async () => await demo.readEditor() === '// was there', 'the text');
    await demo.clickDelete();
    await demo.waitForQuestion();

    // Before the change is noticed.
    await stopLooking();
    await write('Red/Late.h', '// changed');
    await demo.answer('Delete');
    await waitFor(async () => await demo.readEditor() === '// changed', 'the text');
    assert.equal((await readTexts('Red'))['Late.h'], '// changed');
    await demo.takeScreenshot('kept.png');

    await lookAgain();
    await demo.clickDelete();
    await demo.answer('Delete');
    await waitFor(async () => !('Late.h' in await readTexts('Red')), 'the file to go');
});

test('goes back to the project of the browser', async () =>
{
    const before = await read('Red');

    // Flower.cpp, which is the first one.
    await demo.clickRow(0);
    await demo.replaceAll('// unsaved');
    await demo.clickCreate();
    assert.match(await demo.answer('Cancel'), /Lose your unsaved changes/);
    assert.equal(await demo.readEditor(), '// unsaved');

    await demo.clickCreate();
    await demo.answer('Lose Changes');
    await waitFor(async () => await demo.readEditor() === starter['Flower.cpp'],
                  'the project');
    assert.deepEqual(await demo.getStored(), starter);
    assert.deepEqual(await read('Red'), before);

    await demo.clickCreate();
    assert.match(await demo.answer('Cancel'), /Start a new project/);
});

test('asks before it opens a folder in place of unsaved text', async context =>
{
    await demo.replaceAll('// unsaved');
    await choose('Red');
    await demo.clickOpen();
    await demo.answer('Cancel');
    assert.deepEqual(await page.evaluate('asked'), []);

    await demo.clickOpen();
    await demo.answer('Lose Changes');
    await waitForPicker();
    context.after(closeFolder);
    assert.equal(await page.evaluate('asked[0].isAfterClick'), true);
    await waitFor(async () => (await demo.readEditor()).includes('on the disk'), 'the folder');
});

test('stays when no folder is chosen', async () =>
{
    await choose(null);
    await demo.clickOpen();
    await waitForPicker();
    await demo.clickExtra();
    await waitFor(() => page.evaluate('asked.length === 2'), 'the second dialog');
    await sleep(200);
    assert.equal(await demo.hasQuestion(), false);
    assert.equal(await demo.readEditor(), starter['Flower.cpp']);
});

test('opens a folder that it may only read, and says so', async context =>
{
    await page.evaluate('void (permission = "denied")');
    await openFolder('Red', `${starter['Flower.cpp']}// on the disk\n`);
    context.after(closeFolder);
    await demo.waitForColour(blue);
    const before = await read('Red');

    await demo.clickRow(1);
    await demo.replaceAll(withColour(green));
    await demo.clickSave();

    // It is built all the same.
    await demo.waitForColour(green);
    await demo.takeScreenshot('read-only.png');
    assert.deepEqual(await read('Red'), before);
    assert.equal(await demo.asksBeforeLeaving(), true);

    await demo.clickDelete();
    await demo.answer('Delete');
    await sleep(300);
    assert.deepEqual(await read('Red'), before);

    // The next save asks again.
    await page.evaluate('void (permission = "granted")');
    await demo.clickRow(1);
    await demo.replaceAll(withColour(red));
    await demo.clickSave();
    await waitForText('Red/Palette.cpp', withColour(red));
});

test('makes a new folder only in an empty one', async context =>
{
    await makeFolder('New', {'.DS_Store': 'hidden'});
    await choose('New');
    await demo.clickExtra();
    await waitForPicker();
    assert.deepEqual(await page.evaluate('asked'), [{mode: 'readwrite', isAfterClick: true}]);
    await waitFor(async () => Object.keys(await readTexts('New')).length === 4, 'the files');
    await demo.waitForMessages(false);
    await waitForText('New/Shared/Palette.h', starter['Shared/Palette.h']);
    assert.deepEqual(await readTexts('New'), {'.DS_Store': 'hidden', ...starter});

    // The new folder is open.
    context.after(closeFolder);
    await demo.clickRow(1);
    await demo.replaceAll(withColour(green));
    await demo.clickSave();
    await waitForText('New/Palette.cpp', withColour(green));
    await demo.waitForColour(green);

    await makeFolder('Full', {'notes.txt': 'mine'});
    await choose('Full');
    await demo.clickExtra();
    await demo.waitForQuestion();
    await demo.takeScreenshot('refused-folder.png');
    assert.match(await demo.answer('OK'), /"Full" already has files/);
    assert.deepEqual(await readTexts('Full'), {'notes.txt': 'mine'});

    await makeFolder('Locked', {});
    await choose('Locked');
    await page.evaluate('void (permission = "denied")');
    await demo.clickExtra();
    assert.match(await demo.answer('OK'), /may not write/);
    assert.deepEqual(await readTexts('Locked'), {});
    await page.evaluate('void (permission = "granted")');
});

test('removes what it wrote when a new folder cannot be finished', async () =>
{
    await makeFolder('Broken', {'.keep': ''});
    await choose('Broken');
    await page.evaluate(`void (FileSystemFileHandle.prototype.createWritable = function()
        {
            if (this.name === 'Palette.h')
                throw new DOMException('The disk is full', 'QuotaExceededError');

            return original.call(this);
        })`);
    await demo.clickExtra();
    assert.match(await demo.answer('OK'), /could not be written: The disk is full/);
    assert.deepEqual(await readTexts('Broken'), {'.keep': ''});
    assert.deepEqual(await run(`const names = [];
        for await (const name of (await find('Broken/x'))[0].keys()) names.push(name);
        return names`), ['.keep']);
});

// The cases of Tests/HotReload/SourceFolderTests.cpp.
test('lists the files that the macOS app does', async () =>
{
    await makeFolder('Kinds', Object.fromEntries(
        ['z.cpp', 'b.cc', 'a.cxx', 'sub folder/deep/c.cpp', '1.h', '2.hh', '3.hpp', '4.hxx',
         '5.inl', 'sub folder/6.ipp', 'main.c', 'CMakeLists.txt', 'README', 'cpp',
         'folder.cpp/notes', 'UPPER.CPP'].map(path => [path, ''])));
    const {content: kinds} = await run('return scan("Kinds")');
    assert.deepEqual(Object.keys(kinds.files).sort(),
                     ['1.h', '2.hh', '3.hpp', '4.hxx', '5.inl', 'UPPER.CPP', 'a.cxx', 'b.cc',
                      'sub folder/6.ipp', 'sub folder/deep/c.cpp', 'z.cpp']);
    assert.equal(kinds.isComplete, true);

    await makeFolder('Skipped', Object.fromEntries(
        ['main.cpp', '.hidden.cpp', '.git/hook.cpp', 'build/CMakeCache.txt',
         'build/generated.cpp', 'build/deps/library.cpp', 'CMakeFiles/CompilerId.cpp',
         'CMakeCache.txt'].map(path => [path, ''])));
    const {content: skipped} = await run('return scan("Skipped")');
    assert.deepEqual(skipped.files, {'main.cpp': ''});

    // main.cpp, build, CMakeFiles and CMakeCache.txt.
    assert.deepEqual(skipped.counts, {files: 1, sources: 1, entries: 4});
    assert.equal((await run('return scan("Skipped", {maxEntries: 4})')).content.isComplete, true);
    assert.equal((await run('return scan("Skipped", {maxEntries: 3})')).content.isComplete, false);
});

test('says why a folder cannot be built', async context =>
{
    await demo.takeScreenshot('browser.png');
    await makeFolder('Headers', {'only.h': ''});
    await choose('Headers');
    await demo.clickOpen();
    await demo.waitForMessages(true);
    context.after(closeFolder);
    assert.equal(await demo.readMessages(), 'The folder has no .cpp, .cc or .cxx files');

    // With the first source it can be.
    for (const [path, text] of Object.entries(starter))
        await write(`Headers/${path}`, text);

    await demo.waitForMessages(false);

    await run(`await write('Many/one more.cpp', '');
        await Promise.all(Array.from({length: 500}, (_, index) =>
            write('Many/' + index + '.h', '')))`);
    await choose('Many');
    await demo.clickOpen();
    await demo.waitForMessages(true);
    assert.equal(await demo.readMessages(), 'The folder has more than 500 C++ files');

    await remove('Many/one more.cpp');
    await waitFor(async () => /has no \.cpp/.test(await demo.readMessages()), 'the message');
    await remove('Many');
    await waitFor(async () => /could not be read/.test(await demo.readMessages()),
                  'the message');
});

test('does not write to a file that is not UTF-8', async context =>
{
    await makeFolder('Latin', {...starter, 'Palette.cpp': withColour(green)});
    await run(`await write('Latin/Late.cpp', new Uint8Array([0x2f, 0x2f, 0xe9, 0x0a]))`);
    await openFolder('Latin');
    context.after(closeFolder);
    await demo.waitForColour(green);

    await demo.clickRow(1);
    await demo.replaceAll('// mine\n');
    await demo.clickSave();
    await sleep(500);
    assert.deepEqual(await run(`const [folder, name] = await find('Latin/Late.cpp');
        return [...new Uint8Array(await (await (await folder.getFileHandle(name)).getFile())
            .arrayBuffer())]`), [0x2f, 0x2f, 0xe9, 0x0a]);
    assert.equal(await demo.asksBeforeLeaving(), true);
    await demo.takeScreenshot('latin.png');
});
