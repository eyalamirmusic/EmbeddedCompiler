// Writes <file>.br beside each file, for Serve.cjs: CompressFiles.cjs <files...>

const fs = require('node:fs');
const zlib = require('node:zlib');

const {BROTLI_PARAM_LGWIN, BROTLI_PARAM_SIZE_HINT, BROTLI_MAX_WINDOW_BITS} = zlib.constants;

for (const file of process.argv.slice(2))
{
    const content = fs.readFileSync(file);

    fs.writeFileSync(`${file}.br`, zlib.brotliCompressSync(content, {
        params: {
            [BROTLI_PARAM_LGWIN]: BROTLI_MAX_WINDOW_BITS,
            [BROTLI_PARAM_SIZE_HINT]: content.length,
        },
    }));
}
