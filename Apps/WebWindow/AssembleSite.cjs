// Makes the folder to publish:
// AssembleSite.cjs <site> <page> [<page>=<folder>...] -- <files...>
//
// The first page becomes index.html, and each other one the index.html of its folder. Links
// between them name the pages' files, and here get the new addresses. The files, which are
// in the pages' folder or below it, go to the same place in a folder named after their hash.
// Servers and browsers can keep old files for a while, and this way a page never gets those
// of another build: they are either its own or missing.

const crypto = require('node:crypto');
const fs = require('node:fs');
const path = require('node:path');

const [site, ...rest] = process.argv.slice(2);
const end = rest.indexOf('--');
const files = rest.slice(end + 1);
const hash = crypto.createHash('sha256');

const pages = rest.slice(0, end).map(argument =>
{
    const [file, folder] = argument.split('=');
    return {file, address: folder ? `${folder}/` : '', root: folder ? '../' : ''};
});

const getName = file => path.relative(path.dirname(pages[0].file), file);

for (const file of files)
    hash.update(getName(file)).update(fs.readFileSync(file));

const build = hash.digest('hex').slice(0, 16);

// Addresses in a page are relative to the folder of the files.
function getHtml({file, root})
{
    const html = fs.readFileSync(file, 'utf8');
    const index = html.replace('<head>', `<head>\n<base href="${root}${build}/">`);

    if (index === html)
        throw new Error(`${file} has no <head>`);

    return pages.reduce(
        (text, page) => text.replaceAll(`href="${getName(page.file)}"`,
                                        `href="../${page.address}"`),
        index);
}

fs.rmSync(site, {recursive: true, force: true});

for (const file of files)
{
    const target = path.join(site, build, getName(file));
    fs.mkdirSync(path.dirname(target), {recursive: true});
    fs.copyFileSync(file, target);
}

// The first one last, as the build system goes by its time.
for (const page of pages.toReversed())
{
    fs.mkdirSync(path.join(site, page.address), {recursive: true});
    fs.writeFileSync(path.join(site, page.address, 'index.html'), getHtml(page));
}
