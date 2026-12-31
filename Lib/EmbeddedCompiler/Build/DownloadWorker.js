// The first job of a visit: gets the compiler's files, which are beside the page, and keeps
// them in the browser. Each line of its output is the bytes loaded, a space and the total.

serveWasmJob(async ({baseUrl, write}) =>
{
    if (baseUrl.startsWith('file:'))
        throw new Error('the page has to come from a web server');

    const {fetchCompiler} = await import(new URL('Downloads.js', baseUrl));
    const {script, wasm, sysroot, saved} = await fetchCompiler(
        ({loaded, total}) => write('stdout', `${loaded} ${total}\n`));

    // The sysroot is only for the browser to keep: each compilation reads it from there.
    const [module] = await Promise.all(
        [wasm.response.arrayBuffer(), sysroot.response.arrayBuffer(), saved]);
    const encoder = new TextEncoder();

    return {
        files: new Map([
            ['module', new Uint8Array(module)],
            ['script', encoder.encode(script)],
            ['sysroot', encoder.encode(sysroot.address)],
        ]),
    };
});
