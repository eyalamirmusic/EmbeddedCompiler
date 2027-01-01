// Runs WebCompiler.js in the worker that calls this, which must not be a module: only
// other workers can load WebCompiler.js, which is not one either.
//
// script is the address of WebCompiler.js and sysroot an ArrayBuffer. files has pairs of a
// path and the content, and the files that are returned are a Map of the same. prepare and
// collect get the file system before and after the job, and collect returns more files.
export async function runCompiler({module, args, files, outputs, script, sysroot, write,
                                   prepare = () => {}, collect = () => []})
{
    importScripts(script);

    const compiler = await createWebCompiler({
        sysroot,
        print: line => write('stdout', `${line}\n`),
        printErr: line => write('stderr', `${line}\n`),
        instantiateWasm(imports, receive)
        {
            const instance = new WebAssembly.Instance(module, imports);
            receive(instance);
            return instance.exports;
        },
    });
    const {FS} = compiler;

    for (const [path, content] of files)
        FS.writeFile(path, content);

    prepare(FS);

    // The compiler's own name is not an argument here.
    const exitCode = compiler.callMain(args.slice(1));
    const made = outputs.filter(path => FS.analyzePath(path).exists)
                     .map(path => [path, FS.readFile(path)]);

    return {exitCode, files: new Map([...made, ...collect(FS)])};
}
