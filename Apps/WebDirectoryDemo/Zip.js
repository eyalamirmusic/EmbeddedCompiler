// A zip file of texts, without compression: makeZip({'Flower.cpp': text}) gives a Blob.
globalThis.makeZip = (() =>
{
    const table = Uint32Array.from({length: 256}, (_, byte) =>
    {
        let value = byte;

        for (let bit = 0; bit < 8; ++bit)
            value = value & 1 ? 0xedb88320 ^ (value >>> 1) : value >>> 1;

        return value;
    });

    const getChecksum = bytes => ~bytes.reduce(
        (value, byte) => table[(value ^ byte) & 0xff] ^ (value >>> 8), ~0) >>> 0;

    // Pairs of a size in bytes, 2 or 4, and a value.
    function makeRecord(...fields)
    {
        const view = new DataView(new ArrayBuffer(
            fields.reduce((total, [size]) => total + size, 0)));
        let position = 0;

        for (const [size, value] of fields)
        {
            if (size === 2)
                view.setUint16(position, value, true);
            else
                view.setUint32(position, value, true);

            position += size;
        }

        return view;
    }

    return files =>
    {
        const encoder = new TextEncoder();
        const now = new Date();
        const time = now.getHours() << 11 | now.getMinutes() << 5 | now.getSeconds() >> 1;
        const date = now.getFullYear() - 1980 << 9 | now.getMonth() + 1 << 5 | now.getDate();
        const contents = [];
        const directory = [];
        let contentsSize = 0;
        let directorySize = 0;

        for (const [path, text] of Object.entries(files))
        {
            const name = encoder.encode(path);
            const data = encoder.encode(text);

            // Version 2.0, names in UTF-8, stored as it is.
            const shared = [[2, 20], [2, 0x800], [2, 0], [2, time], [2, date],
                            [4, getChecksum(data)], [4, data.length], [4, data.length],
                            [2, name.length], [2, 0]];
            const header = makeRecord([4, 0x04034b50], ...shared);
            const entry = makeRecord([4, 0x02014b50], [2, 20], ...shared,
                                     [2, 0], [2, 0], [2, 0], [4, 0], [4, contentsSize]);

            contents.push(header, name, data);
            directory.push(entry, name);
            contentsSize += header.byteLength + name.length + data.length;
            directorySize += entry.byteLength + name.length;
        }

        const count = Object.keys(files).length;
        const end = makeRecord([4, 0x06054b50], [2, 0], [2, 0], [2, count], [2, count],
                               [4, directorySize], [4, contentsSize], [2, 0]);

        return new Blob([...contents, ...directory, end], {type: 'application/zip'});
    };
})();
