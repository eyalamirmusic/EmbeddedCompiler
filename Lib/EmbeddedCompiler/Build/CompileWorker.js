// One compilation. The environment has the addresses that DownloadWorker.js returned.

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

    return runCompiler({...job, script, sysroot: content});
});
