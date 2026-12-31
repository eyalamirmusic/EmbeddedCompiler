import {loadCompiler} from './Downloads.js';
import {OutputLog} from './OutputLog.js';
import {startWasmJob} from './WasmJob/WasmJob.js';

const getElement = id => document.getElementById(id);
const [source, input, runButton, stopButton, status] =
    ['source', 'input', 'run', 'stop', 'status'].map(getElement);
const log = new OutputLog(getElement('output'));

let compiler = null;
let job = null;

const formatSize = bytes => `${(bytes / 1e6).toFixed(1)} MB`;
const formatTime = milliseconds => `${(milliseconds / 1000).toFixed(2)} s`;

function setRunning(running)
{
    runButton.disabled = running;
    stopButton.disabled = !running;
}

async function runJob(options)
{
    const start = performance.now();
    job = startWasmJob({...options, onOutput: (text, stream) => log.add(text, stream)});

    return {...await job.result, time: performance.now() - start};
}

const compile = () => runJob({
    module: compiler.module,
    args: ['EmbeddedCompiler', 'c++', '-s', 'main.cpp', '-o', 'main.wasm'],
    files: {'main.cpp': source.value},
    outputs: ['main.wasm'],
    createWorker: () => new Worker(new URL('CompilerWorker.js', import.meta.url)),
    resources: {script: compiler.script, sysroot: compiler.sysroot},
});

const runProgram = module => runJob({module, args: ['main'], stdin: input.value});

function describeCrash({message, stackOverflow}, name, advice)
{
    return stackOverflow
        ? `${name} used all of the browser's stack. ${advice}`
        : `${name} crashed: ${message}`;
}

// Returns what to show in the status line.
async function compileAndRun()
{
    status.textContent = 'Compiling...';
    const compilation = await compile();

    if (compilation.status === 'terminated')
        return 'Stopped while compiling.';

    if (compilation.status === 'crashed')
    {
        log.addNote(describeCrash(
            compilation, 'The compiler', 'The source may nest templates too deeply.'));
        return 'The compiler crashed.';
    }

    if (compilation.exitCode !== 0)
        return `Compilation failed with exit code ${compilation.exitCode}`
               + ` after ${formatTime(compilation.time)}.`;

    const compiled = `Compiled and linked in ${formatTime(compilation.time)}`;
    status.textContent = `${compiled}. Running...`;

    const module = await WebAssembly.compile(compilation.files['main.wasm']);
    const execution = await runProgram(module);

    if (execution.status === 'terminated')
        return `${compiled}, stopped after ${formatTime(execution.time)}.`;

    if (execution.status === 'crashed')
    {
        log.addNote(describeCrash(
            execution, 'The program', 'It may call itself without an end.'));
        return `${compiled}. The program crashed.`;
    }

    return `${compiled}, ran in ${formatTime(execution.time)}, exit code ${execution.exitCode}.`;
}

async function run()
{
    setRunning(true);
    log.clear();

    try
    {
        status.textContent = await compileAndRun();
    }
    catch (error)
    {
        status.textContent = `Failed: ${error.message}`;
    }

    setRunning(false);
}

async function load()
{
    const start = performance.now();
    status.textContent = 'Loading the compiler...';

    try
    {
        compiler = await loadCompiler(({loaded, total}) => status.textContent =
            `Downloading the compiler: ${formatSize(loaded)} of ${formatSize(total)}`);
    }
    catch (error)
    {
        status.textContent = `The compiler could not be loaded: ${error.message}`;
        return;
    }

    const origin = compiler.isCached ? 'this browser\'s cache' : 'the server';
    status.textContent = `Ready. Loaded the compiler from ${origin} in `
                         + `${formatTime(performance.now() - start)}.`;
    setRunning(false);
}

runButton.onclick = run;
stopButton.onclick = () => job.terminate();
load();
