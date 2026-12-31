// The worker's side of WasmJob.js. A worker's script calls serveWasmJob() once, with the
// function that runs its kind of module:
//
//     serveWasmJob(async ({module, args, files, outputs, stdin, environment,
//                          resources, write}) => ({exitCode, files}));
//
// It gets what startWasmJob() was given, with stdin as a Uint8Array, and
// write(stream, text or bytes) for output. It returns the exit code and an object of the
// output files, as Uint8Arrays. What it throws is reported as a crash.

export function serveWasmJob(run)
{
    const encoder = new TextEncoder();

    // Sent as it comes: once the job is in an endless loop, nothing else could send it.
    function write(stream, content)
    {
        const bytes = typeof content === 'string' ? encoder.encode(content) : content;
        self.postMessage({type: 'output', stream, bytes});
    }

    self.onmessage = async ({data}) =>
    {
        try
        {
            const {exitCode, files = {}} = await run({...data, write});
            self.postMessage({type: 'exited', exitCode, files});
        }
        catch (error)
        {
            self.postMessage({
                type: 'crashed',
                message: String(error?.message ?? error),
                stackOverflow: isStackOverflow(error),
            });
        }
    };

    self.postMessage({type: 'ready'});
}

function isStackOverflow(error)
{
    // Firefox has an InternalError of its own.
    return (error instanceof RangeError && /call stack/i.test(error.message))
           || /too much recursion/i.test(error?.message);
}
