// Downloads the compiler's files, and keeps them for later visits.
//
// WebCompiler.json, which WriteManifest.cjs makes, has the size and hash of each file. The
// hash is part of the address, and so of the key in the cache: a new build is downloaded,
// and the files of the old one are removed.

const cacheName = 'WebCompiler';

// Without the folder, which is another one in each build that is published.
const getCacheKey = address => new URL(`/${address.split('/').pop()}`, address).href;

// Returns {isCached, script, module, sysroot}: the address of WebCompiler.js, the compiled
// module and an ArrayBuffer. For onProgress see fetchCompiler().
export async function loadCompiler(onProgress)
{
    const {isCached, script, wasm, sysroot, saved} = await fetchCompiler(onProgress);
    const [module, sysrootContent] = await Promise.all([
        WebAssembly.compileStreaming(wasm.response),
        sysroot.response.arrayBuffer(),
        saved,
    ]);

    return {isCached, script, module, sysroot: sysrootContent};
}

// Returns {isCached, script, wasm, sysroot, saved}: the address of WebCompiler.js, and
// {address, response} for the other two files, both of which have to be read. Leaving the
// page before the promise saved has settled would end a write, and the next visit would
// download that file again.
//
// Calls onProgress({loaded, total}) as downloads go on: bytes after decompression, of the
// files that are not in the cache.
export async function fetchCompiler(onProgress)
{
    // Not relative to the caller, which may be a worker without an address of its own.
    const manifestAddress = new URL('WebCompiler.json', import.meta.url);
    const manifest = await (await fetchFile(manifestAddress, {cache: 'no-cache'})).json();
    const getAddress = name => new URL(`${name}?${manifest[name].hash}`, import.meta.url).href;
    const names = ['WebCompiler.wasm', 'WebCompiler.sysroot'];
    const addresses = names.map(getAddress);

    const keys = addresses.map(getCacheKey);

    const cache = await openCache();
    await removeOthers(cache, keys);

    const cached = await Promise.all(keys.map(key => cache?.match(key)));
    const total = names.reduce(
        (size, name, index) => size + (cached[index] ? 0 : manifest[name].size), 0);
    const writes = [];
    let loaded = 0;

    async function download(address)
    {
        const response = await fetchFile(address);
        const counted = response.body.pipeThrough(new TransformStream({
            transform(chunk, controller)
            {
                loaded += chunk.length;
                onProgress({loaded, total});
                controller.enqueue(chunk);
            },
        }));

        // Without the other headers, which describe the compressed file.
        const result = new Response(
            counted, {headers: {'Content-Type': response.headers.get('Content-Type')}});

        // It is only slower next time if there is no space.
        if (cache)
            writes.push(cache.put(getCacheKey(address), result.clone())
                            .catch(error => console.warn(error)));

        return result;
    }

    const [wasm, sysroot] = await Promise.all(addresses.map(async (address, index) => (
        {address, response: cached[index] ?? await download(address)})));

    return {
        isCached: total === 0,
        script: getAddress('WebCompiler.js'),
        wasm,
        sysroot,
        saved: Promise.all(writes),
    };
}

// One file of an earlier fetchCompiler(), by its address.
export async function fetchAgain(address)
{
    const cache = await openCache();
    return await cache?.match(getCacheKey(address)) ?? fetchFile(address);
}

async function fetchFile(address, options)
{
    const response = await fetch(address, options);

    if (!response.ok)
        throw new Error(`${response.url}: ${response.status} ${response.statusText}`);

    return response;
}

// There is no cache on pages that are neither local nor from HTTPS, nor in some private
// windows.
async function openCache()
{
    try
    {
        return await caches.open(cacheName);
    }
    catch
    {
        return null;
    }
}

async function removeOthers(cache, keys)
{
    for (const request of await cache?.keys() ?? [])
        if (!keys.includes(request.url))
            await cache.delete(request);
}
