// The part of WASI preview 1 that a console program needs: its arguments, environment and
// standard streams, clocks and random numbers. There are no files, and no sleeping.
//
//     const wasi = createWasi({args: ['program'], stdin: bytes, write});
//     const instance = await WebAssembly.instantiate(module, wasi.getImports(module));
//     const exitCode = wasi.run(instance);

const namespace = 'wasi_snapshot_preview1';

const Errno = {success: 0, badf: 8, inval: 28, nosys: 52, spipe: 70};
const Clock = {realtime: 0, monotonic: 1};

const characterDevice = 2;
const readRight = 1n << 1n;
const writeRight = 1n << 6n;

// How proc_exit gets out of the program.
class Exit
{
    constructor(code)
    {
        this.code = code;
    }
}

// - args: the program's arguments, the first of which is its name
// - environment: an object of strings
// - stdin: a Uint8Array of all input
// - write(stream, bytes): called with 'stdout' or 'stderr' at every write. The bytes are
//   a copy, and can end within a character.
export function createWasi({args = [], environment = {}, stdin = new Uint8Array(), write})
{
    let memory = null;
    let unread = stdin;

    // Memory can grow, which detaches earlier views.
    const view = () => new DataView(memory.buffer);
    const getBytes = (address, size) => new Uint8Array(memory.buffer, address, size);
    const setSize = (address, size) => view().setUint32(address, size, true);

    const encoder = new TextEncoder();
    const encode = strings => strings.map(string => encoder.encode(`${string}\0`));
    const encodedArgs = encode(args);
    const encodedEnvironment =
        encode(Object.entries(environment).map(([name, value]) => `${name}=${value}`));

    function getSizes(strings, countAddress, sizeAddress)
    {
        setSize(countAddress, strings.length);
        setSize(sizeAddress, strings.reduce((size, string) => size + string.length, 0));
        return Errno.success;
    }

    function getStrings(strings, pointersAddress, address)
    {
        for (const string of strings)
        {
            setSize(pointersAddress, address);
            getBytes(address, string.length).set(string);
            pointersAddress += 4;
            address += string.length;
        }

        return Errno.success;
    }

    function getBuffers(address, count)
    {
        return Array.from({length: count}, (_, index) => getBytes(
            view().getUint32(address + index * 8, true),
            view().getUint32(address + index * 8 + 4, true)));
    }

    // In nanoseconds; null if there is no such clock.
    function getTime(clock)
    {
        if (clock === Clock.realtime)
            return BigInt(Date.now()) * 1_000_000n;

        if (clock === Clock.monotonic)
            return BigInt(Math.round(performance.now() * 1000)) * 1000n;

        return null;
    }

    const isStream = file => file >= 0 && file <= 2;
    const failUnlessStream = error => file => isStream(file) ? error : Errno.badf;

    const functions = {
        args_sizes_get: (count, size) => getSizes(encodedArgs, count, size),
        args_get: (pointers, address) => getStrings(encodedArgs, pointers, address),
        environ_sizes_get: (count, size) => getSizes(encodedEnvironment, count, size),
        environ_get: (pointers, address) => getStrings(encodedEnvironment, pointers, address),

        clock_res_get(clock, address)
        {
            if (getTime(clock) === null)
                return Errno.inval;

            view().setBigUint64(address, 1_000_000n, true);
            return Errno.success;
        },

        clock_time_get(clock, precision, address)
        {
            const time = getTime(clock);

            if (time === null)
                return Errno.inval;

            view().setBigUint64(address, time, true);
            return Errno.success;
        },

        random_get(address, size)
        {
            // The most that one call may ask for.
            const limit = 65536;

            for (let offset = 0; offset < size; offset += limit)
                crypto.getRandomValues(getBytes(address + offset, Math.min(limit, size - offset)));

            return Errno.success;
        },

        fd_read(file, buffers, count, sizeAddress)
        {
            if (file !== 0)
                return Errno.badf;

            let size = 0;

            for (const buffer of getBuffers(buffers, count))
            {
                const bytes = unread.subarray(0, buffer.length);
                buffer.set(bytes);
                unread = unread.subarray(bytes.length);
                size += bytes.length;
            }

            setSize(sizeAddress, size);
            return Errno.success;
        },

        fd_write(file, buffers, count, sizeAddress)
        {
            if (file !== 1 && file !== 2)
                return Errno.badf;

            const parts = getBuffers(buffers, count);
            const bytes = new Uint8Array(parts.reduce((size, part) => size + part.length, 0));
            let offset = 0;

            for (const part of parts)
            {
                bytes.set(part, offset);
                offset += part.length;
            }

            if (bytes.length > 0)
                write(file === 1 ? 'stdout' : 'stderr', bytes);

            setSize(sizeAddress, bytes.length);
            return Errno.success;
        },

        // A character device that cannot seek is a terminal to the C library, which then
        // writes every line at once.
        fd_fdstat_get(file, address)
        {
            if (!isStream(file))
                return Errno.badf;

            getBytes(address, 24).fill(0);
            view().setUint8(address, characterDevice);
            view().setBigUint64(address + 8, file === 0 ? readRight : writeRight, true);
            return Errno.success;
        },

        fd_close: failUnlessStream(Errno.success),
        fd_seek: failUnlessStream(Errno.spipe),
        fd_tell: failUnlessStream(Errno.spipe),
        sched_yield: () => Errno.success,

        proc_exit(code)
        {
            throw new Exit(code);
        },
    };

    // What a module imports beyond these does not keep it from starting. Its calls fail:
    // there are no files other than the streams.
    function getFunction(name)
    {
        return functions[name]
               ?? (() => name.startsWith('fd_') ? Errno.badf : Errno.nosys);
    }

    return {
        getImports(module)
        {
            const names = WebAssembly.Module.imports(module)
                .filter(entry => entry.module === namespace && entry.kind === 'function')
                .map(entry => entry.name);

            return {[namespace]: Object.fromEntries(names.map(name => [name, getFunction(name)]))};
        },

        // Returns the exit code. A crash of the program is thrown.
        run(instance)
        {
            memory = instance.exports.memory;

            try
            {
                instance.exports._start();
                return 0;
            }
            catch (error)
            {
                if (error instanceof Exit)
                    return error.code;

                throw error;
            }
        },
    };
}
