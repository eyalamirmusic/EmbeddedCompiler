// Part of WebCompiler.js: createWebCompiler({sysroot}) takes the ArrayBuffer that
// PackSysroot.cjs made. The files are views of it rather than copies, and read-only, so
// that any number of instances can take the same one.
Module['preRun'] = [unpackSysroot].concat(Module['preRun'] ?? []);

function unpackSysroot()
{
    const sysroot = Module['sysroot'];

    if (!sysroot)
        return;

    const indexSize = new DataView(sysroot).getUint32(0, true);
    const index = new TextDecoder().decode(new Uint8Array(sysroot, 4, indexSize));
    let offset = 4 + indexSize;

    for (const [path, size] of JSON.parse(index))
    {
        // Where getExecutablePath() in Clang.cpp says the compiler is.
        const file = `/EmbeddedCompiler/${path}`;

        FS.mkdirTree(file.slice(0, file.lastIndexOf('/')));
        FS.writeFile(file, new Uint8Array(sysroot, offset, size), {canOwn: true, mode: 0o444});
        offset += size;
    }
}
