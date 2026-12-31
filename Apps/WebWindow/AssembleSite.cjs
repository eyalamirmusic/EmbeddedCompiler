// Makes the folder to publish: AssembleSite.cjs <site> <page> <files...>
//
// The page becomes index.html, and the files go in a folder named after their hash. Servers
// and browsers can keep old files for a while, and this way a page never gets those of
// another build: they are either its own or missing.

const crypto = require('node:crypto');
const fs = require('node:fs');
const path = require('node:path');

const [site, page, ...files] = process.argv.slice(2);
const hash = crypto.createHash('sha256');

for (const file of files)
    hash.update(path.basename(file)).update(fs.readFileSync(file));

const build = hash.digest('hex').slice(0, 16);
const html = fs.readFileSync(page, 'utf8');
const index = html.replace('<head>', `<head>\n<base href="${build}/">`);

if (index === html)
    throw new Error(`${page} has no <head>`);

fs.rmSync(site, {recursive: true, force: true});
fs.mkdirSync(path.join(site, build), {recursive: true});

for (const file of files)
    fs.copyFileSync(file, path.join(site, build, path.basename(file)));

fs.writeFileSync(path.join(site, 'index.html'), index);
