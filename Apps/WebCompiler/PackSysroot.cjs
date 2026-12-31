// Packs files into one, for UnpackSysroot.js: PackSysroot.cjs <list> <package>
//
// Each line of the list is a path in the package, a tab, and the file to pack. The
// package is the length of a JSON text as a 32-bit little-endian number, that text, and
// the contents of all files. The text is an array of each file's path and size.

const fs = require('node:fs');

const [list, output] = process.argv.slice(2);

const files = fs.readFileSync(list, 'utf8')
    .split('\n')
    .filter(line => line !== '')
    .map(line =>
    {
        const [path, file] = line.split('\t');
        return {path, content: fs.readFileSync(file)};
    });

const index = Buffer.from(JSON.stringify(files.map(file => [file.path, file.content.length])));
const indexSize = Buffer.alloc(4);
indexSize.writeUInt32LE(index.length);

fs.writeFileSync(output, Buffer.concat([indexSize, index, ...files.map(file => file.content)]));
