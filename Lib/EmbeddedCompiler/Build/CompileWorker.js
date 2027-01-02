// One compilation. The environment has the addresses that DownloadWorker.js returned.
//
// With --compile-cache=<folder> among the arguments, the files below that folder are what
// the last job kept there, and those that are worth keeping are returned. One without
// content is a file that the page has already.

const cacheOption = '--compile-cache=';

// The cache takes only results of the same compiler, and knows it by this file.
const compilerPath = '/EmbeddedCompiler/EmbeddedCompiler';

function createCache(folder, files)
{
    // To tell the files that this job uses. The cache deletes what is a week old.
    const earlier = (Math.floor(Date.now() / 1000) - 60) * 1000;
    const toKeep = path => [path, new Uint8Array()];

    return {
        prepare(FS)
        {
            FS.writeFile(compilerPath, '');
            FS.utime(compilerPath, 0, 0);

            // The cache uses no folder that others can write to.
            FS.mkdir(folder, 0o700);

            for (const [path, content] of files)
            {
                FS.writeFile(path, content, {canOwn: true});
                FS.utime(path, earlier, earlier);
            }
        },

        // All that this job used, or as it was if nothing is new.
        collect(FS)
        {
            const found = FS.readdir(folder)
                              .filter(name => name !== '.' && name !== '..')
                              .map(name => ({path: `${folder}/${name}`}))
                              .map(({path}) => ({path, ...FS.stat(path)}))
                              .filter(({size}) => size > 0);
            const isNew = ({mtime}) => mtime.getTime() > earlier;
            const isUsed = file => isNew(file) || file.atime.getTime() > earlier;

            if (!found.some(isNew))
                return files.map(([path]) => toKeep(path));

            return found.filter(isUsed).map(
                file => isNew(file) ? [file.path, FS.readFile(file.path)] : toKeep(file.path));
        },
    };
}

// The cache may not cause a crash that would not be there without it. It is silent about
// its own, and what has written something is the usual compilation.
async function compileWithCache(compile, {args, files, write, ...job}, cacheArgument)
{
    const internalCompilerError = 70;
    const folder = cacheArgument.slice(cacheOption.length);
    const isCached = ([path]) => path.startsWith(`${folder}/`);
    const sources = [...files].filter(file => !isCached(file));
    let hasWritten = false;

    const writeAndNote = (stream, text) =>
    {
        // Emscripten's own, which the page gets as the crash's message.
        if (!hasWritten && text.startsWith('Aborted('))
            return;

        hasWritten = true;
        write(stream, text);
    };

    try
    {
        const result = await compile({
            ...job, args, files: sources, write: writeAndNote,
            ...createCache(folder, [...files].filter(isCached)),
        });

        if (hasWritten || result.exitCode !== internalCompilerError)
            return result;
    }
    catch (error)
    {
        if (hasWritten)
            throw error;
    }

    const result = await compile({
        ...job, args: args.filter(argument => argument !== cacheArgument), files: sources, write,
    });

    // Tells the page to do without from now on.
    if (result.exitCode !== internalCompilerError)
        result.files.set(`${folder}/crashed`, new Uint8Array());

    return result;
}

serveWasmJob(async ({environment, baseUrl, ...job}) =>
{
    const {script, sysroot} = Object.fromEntries(
        environment.map(variable => variable.split(/=(.*)/s)));

    async function load()
    {
        const [{fetchAgain}, {runCompiler}] = await Promise.all(
            ['Downloads.js', 'RunCompiler.js'].map(name => import(new URL(name, baseUrl))));

        // runCompiler() loads the script by its address, and has it from this request.
        const [response] = await Promise.all([sysroot, script].map(fetchAgain));
        return {runCompiler, content: await response.arrayBuffer()};
    }

    // A server has only the files of its latest build.
    const {runCompiler, content} = await load().catch(error =>
    {
        throw new Error(`${error.message}. The site may have been updated: copy your source `
                        + 'and reload the page.');
    });

    const compile = options => runCompiler({...options, script, sysroot: content});
    const cacheArgument = job.args.find(argument => argument.startsWith(cacheOption));

    return cacheArgument ? compileWithCache(compile, job, cacheArgument) : compile(job);
});
