// The worker for programs made for WASI. They have no files, see Wasi.js.

import {serveWasmJob} from './ServeWasmJob.js';
import {createWasi} from './Wasi.js';

serveWasmJob(async ({module, args, files, outputs, stdin, environment, write}) =>
{
    if (Object.keys(files).length > 0 || outputs.length > 0)
        throw new Error('WASI programs cannot use files yet');

    const wasi = createWasi({args, environment, stdin, write});
    const instance = await WebAssembly.instantiate(module, wasi.getImports(module));

    return {exitCode: wasi.run(instance)};
});
