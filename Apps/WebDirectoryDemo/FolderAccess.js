// Folders of the user's computer, for FolderAccess.cpp, which calls these functions.
//
// Each of them takes an object, and a function for its answers. Those that open a folder
// show the browser's dialog before they return, as it has to be while a click counts.
//
// Nothing here writes, replaces or removes a file but what save() and create() are given.
globalThis.folderAccess = (() =>
{
    const watchInterval = 1000;

    // A search of a big folder is not repeated before this many times what it took.
    const pausePerScan = 20;

    // Some editors save by replacing the file, which for a moment is not there.
    const settlingTime = 200;

    const folders = new Map();

    const sleep = time => new Promise(resolve => setTimeout(resolve, time));
    const isMissing = ({name}) => name === 'NotFoundError';
    const isHidden = name => name.startsWith('.');

    // Waits for the first argument, and gives null if that is not there.
    async function orNull(promise)
    {
        try
        {
            return await promise;
        }
        catch (error)
        {
            if (isMissing(error))
                return null;

            throw error;
        }
    }

    // With the byte order mark, for the file to keep it. What is not UTF-8 would not stay
    // the same when it is written again, and is only for reading.
    async function read(file)
    {
        const bytes = await file.arrayBuffer();
        const {lastModified, size} = file;
        const decode = fatal =>
            new TextDecoder('utf-8', {ignoreBOM: true, fatal}).decode(bytes);

        try
        {
            return {lastModified, size, text: decode(true), isText: true};
        }
        catch
        {
            return {lastModified, size, text: decode(false), isText: false};
        }
    }

    // Asks if there was a click or key just before. Without one it is no.
    async function mayWrite(handle)
    {
        const options = {mode: 'readwrite'};

        try
        {
            return await handle.queryPermission(options) === 'granted'
                || await handle.requestPermission(options) === 'granted';
        }
        catch (error)
        {
            console.warn(error);
            return false;
        }
    }

    class Folder
    {
        isOpen = true;
        #handle;
        #rules;
        #known = new Map();
        #reported = null;
        #queue = Promise.resolve();

        // The rules are those of SourceFolderRules.h. The handle is the browser's, or what
        // makeFolderOfCopies() returns.
        constructor(handle, rules)
        {
            this.#handle = handle;
            this.#rules = rules;
        }

        async getContent() { return this.#run(() => this.#report()); }

        // Calls it with the content when that has changed.
        async watch(onChanged)
        {
            let pause = watchInterval;

            while (this.isOpen)
            {
                await sleep(pause);

                if (!this.isOpen || document.hidden)
                    continue;

                const start = performance.now();
                await this.#run(() => this.#check(onChanged));
                pause = Math.max(watchInterval, (performance.now() - start) * pausePerScan);
            }
        }

        // Each change has the text that is expected there, and the one to write: null for
        // no file. One that finds another text leaves the file as it is.
        async save(changes)
        {
            if (!await mayWrite(this.#handle))
                return {canSave: false, files: []};

            return this.#run(async () =>
            {
                const files = [];

                for (const change of changes)
                    files.push(await this.#saveFile(change));

                return {canSave: true, files};
            });
        }

        // Returns why not, or an empty text.
        async writeStarter(files)
        {
            for await (const name of this.#handle.keys())
                if (!isHidden(name))
                    return `"${this.#handle.name}" already has files. Choose an empty folder.`;

            const written = [];

            try
            {
                for (const [path, text] of Object.entries(files))
                {
                    written.push(path);
                    await this.#write(path, text);
                }

                return '';
            }
            catch (error)
            {
                for (const path of written)
                    await this.#removeWritten(path);

                return `"${this.#handle.name}" could not be written: ${error.message}`;
            }
        }

        // One after another, for what is read must not be half of what is written.
        #run(task)
        {
            const result = this.#queue.then(task);
            this.#queue = result.catch(error => console.warn(error));
            return result;
        }

        async #check(onChanged)
        {
            const last = this.#reported;
            let content = await this.#report();

            if (this.#hasSame(last, content, () => true))
            {
                if (!this.#hasSame(last, content, (a, b) => a === b))
                    onChanged(content);

                return;
            }

            await sleep(settlingTime);
            content = await this.#report();

            if (!this.#hasSame(last, content, (a, b) => a === b))
                onChanged(content);
        }

        #hasSame(last, content, areSame)
        {
            const paths = Object.keys(content.files);

            return last.readError === content.readError
                && last.isComplete === content.isComplete
                && paths.length === Object.keys(last.files).length
                && paths.every(path => path in last.files
                                       && areSame(last.files[path], content.files[path]));
        }

        async #report()
        {
            const {handles, ...content} = await this.#scan();
            const known = new Map();

            for (const [path, handle] of handles)
            {
                const file = await this.#readChanged(path, handle);

                if (file)
                    known.set(path, file);
            }

            // Nothing is known of them while the folder cannot be read.
            if (content.isComplete)
                this.#known = known;

            this.#reported = {
                name: this.#handle.name,
                files: Object.fromEntries([...known].map(([path, {text}]) => [path, text])),
                ...content,
            };

            return this.#reported;
        }

        async #readChanged(path, handle)
        {
            const last = this.#known.get(path);

            try
            {
                const file = await handle.getFile();
                const isSame = last?.lastModified === file.lastModified
                    && last.size === file.size;

                return isSame ? last : await read(file);
            }
            catch (error)
            {
                // One that another program is writing can be read the next time.
                return isMissing(error) ? null : last;
            }
        }

        // As scanSourceFolder() of SourceFolder.cpp.
        async #scan()
        {
            const {maxFiles, maxEntries, sourceExtensions, headerExtensions, cmakeFilesFolder,
                   cmakeCacheFile} = this.#rules;
            const counts = {files: 0, sources: 0, entries: 0};
            const handles = new Map();
            const isOver = () => counts.files > maxFiles || counts.entries > maxEntries;
            const hasExtension = (name, extensions) => extensions.split(';').some(
                extension => name.toLowerCase().endsWith(`.${extension}`));

            const isBuildFolder = async folder => folder.name === cmakeFilesFolder
                || await folder.getFileHandle(cmakeCacheFile).then(() => true, () => false);

            async function search(folder, prefix)
            {
                for await (const entry of folder.values())
                {
                    if (isHidden(entry.name))
                        continue;

                    ++counts.entries;

                    const path = prefix + entry.name;
                    const isSource = hasExtension(entry.name, sourceExtensions);

                    if (entry.kind === 'directory')
                    {
                        // What cannot be read below the folder is left out.
                        if (!isOver() && !await isBuildFolder(entry))
                            await search(entry, `${path}/`).catch(() => {});
                    }
                    else if (isSource || hasExtension(entry.name, headerExtensions))
                    {
                        ++counts.files;
                        counts.sources += isSource ? 1 : 0;
                        handles.set(path, entry);
                    }

                    if (isOver())
                        return;
                }
            }

            try
            {
                await search(this.#handle, '');
            }
            catch (error)
            {
                return {counts, handles: new Map(), readError: error.message,
                        isComplete: false};
            }

            return isOver()
                ? {counts, handles: new Map(), readError: '', isComplete: false}
                : {counts, handles, readError: '', isComplete: true};
        }

        // Returns what is in the file now, and how it went.
        async #saveFile({path, before, after})
        {
            try
            {
                const handle = await this.#find(path);
                const now = handle ? await read(await handle.getFile()) : null;
                const text = now ? now.text : null;

                if (text === after)
                    return this.#note(path, text, 'saved');

                if (text !== before)
                    return this.#note(path, text, 'changed');

                if (after === null)
                {
                    const [folder, name] = await this.#getPlace(path, false);
                    await folder.removeEntry(name);
                    this.#known.delete(path);
                }
                else if (now && !now.isText)
                {
                    return {path, text, state: 'failed', message: 'It is not UTF-8 text'};
                }
                else
                {
                    const written = await this.#write(path, after);
                    this.#known.set(path, await read(await written.getFile()));
                }

                return this.#note(path, after, 'saved');
            }
            catch (error)
            {
                return {path, text: before, state: 'failed', message: error.message};
            }
        }

        // The next look at the folder should find no change in what is known already.
        #note(path, text, state)
        {
            if (text === null)
                delete this.#reported.files[path];
            else
                this.#reported.files[path] = text;

            return {path, text, state, message: ''};
        }

        async #find(path)
        {
            const place = await orNull(this.#getPlace(path, false));
            return place && await orNull(place[0].getFileHandle(place[1]));
        }

        // The folder of a file, and its name there.
        async #getPlace(path, create)
        {
            const names = path.split('/');
            const name = names.pop();
            let folder = this.#handle;

            for (const part of names)
                folder = await folder.getDirectoryHandle(part, {create});

            return [folder, name];
        }

        // The browser writes to another file, which takes the place of this one at the end.
        async #write(path, text)
        {
            const isNew = !await this.#find(path);
            const [folder, name] = await this.#getPlace(path, true);
            const handle = await folder.getFileHandle(name, {create: true});
            let stream = null;

            try
            {
                stream = await handle.createWritable();
                await stream.write(text);
                await stream.close();
                return handle;
            }
            catch (error)
            {
                await stream?.abort().catch(() => {});

                if (isNew)
                    await folder.removeEntry(name).catch(() => {});

                throw error;
            }
        }

        // Also the folders that are empty without it: others are not removed.
        async #removeWritten(path)
        {
            const names = path.split('/');

            while (names.length)
            {
                const place = await this.#getPlace(names.join('/'), false).catch(() => null);
                await place?.[0].removeEntry(place[1]).catch(() => {});
                names.pop();
            }
        }
    }

    // The files of an <input>, as much like a folder of the browser as Folder needs.
    function makeFolderOfCopies(files)
    {
        const makeFolder = name =>
        {
            const entries = new Map();

            return {
                kind: 'directory',
                name,
                entries,
                values: () => entries.values(),
                async getFileHandle(file)
                {
                    if (entries.get(file)?.kind !== 'file')
                        throw new DOMException('There is no such file', 'NotFoundError');

                    return entries.get(file);
                },
            };
        };

        const getFolder = (folder, name) =>
        {
            if (!folder.entries.has(name))
                folder.entries.set(name, makeFolder(name));

            return folder.entries.get(name);
        };

        const top = makeFolder(files[0].webkitRelativePath.split('/')[0]);

        for (const file of files)
        {
            const folderNames = file.webkitRelativePath.split('/').slice(1, -1);
            folderNames.reduce(getFolder, top)
                .entries.set(file.name, {kind: 'file', name: file.name,
                                         getFile: async () => file});
        }

        return top;
    }

    // Null if the user chose none.
    function askForCopies()
    {
        const input = document.createElement('input');
        input.type = 'file';
        input.webkitdirectory = true;
        input.hidden = true;
        document.body.append(input);

        return new Promise(resolve =>
        {
            input.onchange = () => resolve(
                input.files.length ? makeFolderOfCopies([...input.files]) : null);
            input.oncancel = () => resolve(null);
            input.click();
        }).finally(() => input.remove());
    }

    async function askForFolder(mode)
    {
        try
        {
            return await showDirectoryPicker({mode});
        }
        catch (error)
        {
            // Also when the user does not permit it.
            if (error.name === 'AbortError')
                return null;

            throw error;
        }
    }

    // Answers with the content of the folder, which the other functions then know by this
    // id, or with an error, or with neither.
    async function open(id, answer, getFolder)
    {
        try
        {
            const opened = await getFolder();

            if (!opened)
                answer({isCancelled: true});
            else if (opened.error)
                answer({error: opened.error});
            else
            {
                folders.set(id, opened.folder);
                const content = await opened.folder.getContent();
                answer({content: {...content, folder: id, canSave: opened.canSave}});
            }
        }
        catch (error)
        {
            answer({error: error.message});
        }
    }

    function download(blob, name)
    {
        const link = document.createElement('a');
        link.href = URL.createObjectURL(blob);
        link.download = name;
        link.click();
        setTimeout(() => URL.revokeObjectURL(link.href), 60_000);
    }

    return {
        canEdit: () => typeof globalThis.showDirectoryPicker === 'function',

        // Asks for reading first: one that may not be written to can still be opened.
        open: ({id, rules}, answer) => open(id, answer, async () =>
        {
            const handle = await askForFolder('read');
            return handle && {folder: new Folder(handle, rules), canSave: await mayWrite(handle)};
        }),

        create: ({id, rules, starter}, answer) => open(id, answer, async () =>
        {
            const handle = await askForFolder('readwrite');

            if (!handle)
                return null;

            if (!await mayWrite(handle))
                return {error: `The browser may not write to "${handle.name}".`};

            const folder = new Folder(handle, rules);
            const error = await folder.writeStarter(starter);
            return error ? {error} : {folder, canSave: true};
        }),

        copy: ({id, rules}, answer) => open(id, answer, async () =>
        {
            const handle = await askForCopies();
            return handle && {folder: new Folder(handle, rules), canSave: false};
        }),

        watch: ({folder}, answer) => folders.get(folder).watch(answer),

        async save({folder, changes}, answer)
        {
            answer(await folders.get(folder).save(changes));
        },

        close(folder)
        {
            const closed = folders.get(folder);
            folders.delete(folder);

            if (closed)
                closed.isOpen = false;
        },

        // One file as it is, and more of them in a zip file.
        download({name, files})
        {
            const paths = Object.keys(files);

            if (paths.length === 1)
                download(new Blob([files[paths[0]]], {type: 'text/plain'}),
                         paths[0].split('/').pop());
            else
                download(makeZip(files), `${name}.zip`);
        },
    };
})();
