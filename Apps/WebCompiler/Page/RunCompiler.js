// Has the input files and nothing else, so that they can have any name.
const folder = '/Files';

// Throws for a path that is not one of a file in the folder.
export function checkPath(path)
{
    const isInside = path !== '' && !path.startsWith('/') && !path.split('/').includes('..');

    if (!isInside)
        throw new Error(`"${path}" is not the path of a file in the folder`);
}

// Runs WebCompiler.js in the worker that calls this, which must not be a module: only
// other workers can load WebCompiler.js, which is not one either.
//
// script is the address of WebCompiler.js and sysroot an ArrayBuffer. files has pairs of a
// path and the content, and the files that are returned are a Map of the same. The paths
// are relative to the folder that the compiler runs in, and can have folders of their own.
// prepare and collect get the file system before and after the job, and collect returns
// more files.
export async function runCompiler({module, args, files, outputs, script, sysroot, write,
                                   prepare = () => {}, collect = () => []})
{
    for (const [path] of files)
        checkPath(path);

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

    FS.mkdirTree(folder);
    FS.chdir(folder);

    for (const [path, content] of files)
    {
        const file = `${folder}/${path}`;
        FS.mkdirTree(file.slice(0, file.lastIndexOf('/')));
        FS.writeFile(file, content);
    }

    prepare(FS);

    // The compiler's own name is not an argument here.
    const exitCode = compiler.callMain(args.slice(1));
    const made = outputs.filter(path => FS.analyzePath(path).exists)
                     .map(path => [path, FS.readFile(path)]);

    return {exitCode, files: new Map([...made, ...collect(FS)])};
}
