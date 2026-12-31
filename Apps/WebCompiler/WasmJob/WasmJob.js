// Runs a WebAssembly module as a job: like a process, with arguments, input files and
// standard streams, in a worker of its own that ends with it.
//
//     const job = startWasmJob({
//         module,
//         args: ['program', '--verbose'],
//         stdin: '1 2 3',
//         onOutput: (text, stream) => log(text),
//     });
//     const result = await job.result;

// Options, of which only module is required:
// - module: a WebAssembly.Module, which any number of jobs can share
// - args: the arguments, the first of which is the program's name
// - stdin: all input, a string or a Uint8Array
// - environment: an object of strings
// - files: input files, an object of a string or Uint8Array for each path
// - outputs: paths of the files to return. Those that the job did not make are left out.
// - onOutput(text, stream): called as output arrives, with stream 'stdout' or 'stderr'
// - createWorker: makes the worker, whose script calls serveWasmJob() from
//   ServeWasmJob.js. Without it the module is a WASI program, which cannot use files.
// - resources: anything else that worker needs. It is copied, so later jobs can have it.
//
// Returns:
// - terminate(): ends the job at once, whatever it is doing. No output comes after it.
// - result: a promise, never rejected, of one of
//     {status: 'exited', exitCode, files}
//     {status: 'crashed', message, stackOverflow}, also if the worker could not start
//     {status: 'terminated'}
export function startWasmJob({
    module,
    args = [],
    stdin = '',
    environment = {},
    files = {},
    outputs = [],
    onOutput = () => {},
    createWorker = createWasiWorker,
    resources = {},
})
{
    const worker = createWorker();
    const decoders = {stdout: new TextDecoder(), stderr: new TextDecoder()};
    const {promise: result, resolve} = makePromise();
    let ended = false;

    function end(value)
    {
        if (ended)
            return;

        ended = true;
        worker.terminate();
        resolve(value);
    }

    function report(stream, text)
    {
        if (text !== '')
            onOutput(text, stream);
    }

    // Output that ended within a character.
    function reportRest()
    {
        for (const [stream, decoder] of Object.entries(decoders))
            report(stream, decoder.decode());
    }

    const crash = message => end({status: 'crashed', message, stackOverflow: false});

    const handlers = {
        // Only now is it certain that the worker listens.
        ready()
        {
            const input = typeof stdin === 'string' ? new TextEncoder().encode(stdin) : stdin;

            worker.postMessage(
                {module, args, stdin: input, environment, files, outputs, resources});
        },

        output: ({stream, bytes}) =>
            report(stream, decoders[stream].decode(bytes, {stream: true})),

        exited({exitCode, files: outputFiles})
        {
            reportRest();
            end({status: 'exited', exitCode, files: outputFiles});
        },

        crashed({message, stackOverflow})
        {
            reportRest();
            end({status: 'crashed', message, stackOverflow});
        },
    };

    worker.onmessage = ({data}) =>
    {
        if (ended)
            return;

        try
        {
            handlers[data.type](data);
        }
        catch (error)
        {
            crash(String(error?.message ?? error));
        }
    };
    worker.onerror = event => crash(event.message || 'The worker could not be loaded');
    worker.onmessageerror = () => crash('The worker sent a message that cannot be read');

    return {result, terminate: () => end({status: 'terminated'})};
}

function createWasiWorker()
{
    return new Worker(new URL('WasiWorker.js', import.meta.url), {type: 'module'});
}

// Promise.withResolvers() is newer than all else that is used here.
function makePromise()
{
    let resolve = null;
    const promise = new Promise(resolvePromise => resolve = resolvePromise);

    return {promise, resolve};
}
