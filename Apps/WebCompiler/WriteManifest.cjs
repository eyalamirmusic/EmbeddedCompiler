// Writes the size and hash of files as JSON, for Downloads.js:
// WriteManifest.cjs <manifest> <files...>

const crypto = require('node:crypto');
const fs = require('node:fs');
const path = require('node:path');

const [manifest, ...files] = process.argv.slice(2);

const entries = files.map(file =>
{
    const content = fs.readFileSync(file);
    const hash = crypto.createHash('sha256').update(content).digest('hex').slice(0, 16);

    return [path.basename(file), {size: content.length, hash}];
});

fs.writeFileSync(manifest, `${JSON.stringify(Object.fromEntries(entries), null, 4)}\n`);
