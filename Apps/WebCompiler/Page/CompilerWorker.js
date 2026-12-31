// The worker for WebCompiler.js, a job of WasmJob.js. Its resources are the ArrayBuffer
// sysroot, and script, the address of WebCompiler.js. It is not a module, see
// RunCompiler.js.

async function runCompilerJob({files, resources, ...job}, runCompiler)
{
    const result = await runCompiler({...job, ...resources, files: Object.entries(files)});
    return {...result, files: Object.fromEntries(result.files)};
}

// reportError() is what the page sees as the worker's error event.
Promise.all([import('./WasmJob/ServeWasmJob.js'), import('./RunCompiler.js')])
    .then(([{serveWasmJob}, {runCompiler}]) =>
        serveWasmJob(job => runCompilerJob(job, runCompiler)))
    .catch(reportError);
