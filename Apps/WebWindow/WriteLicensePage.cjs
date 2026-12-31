// Writes all texts below a folder as one page, because a web server may not list folders:
// WriteLicensePage.cjs <page> <folder of the texts>

const fs = require('node:fs');
const path = require('node:path');

const [page, folder] = process.argv.slice(2);

const escape = text =>
    text.replace(/[&<>]/g, character => `&#${character.charCodeAt(0)};`);

// README.md has the version and source of each component, and then comes the project's own.
const first = ['README.md', 'EmbeddedCompiler/LICENSE'];
const others = fs.readdirSync(folder, {recursive: true, withFileTypes: true})
    .filter(entry => entry.isFile())
    .map(entry => path.relative(folder, path.join(entry.parentPath, entry.name)))
    .filter(name => !first.includes(name))
    .sort();

const sections = [...first, ...others].map(name =>
{
    const text = fs.readFileSync(path.join(folder, name), 'utf8');
    return `<h2>${escape(name)}</h2>\n<pre>${escape(text)}</pre>\n`;
});

fs.writeFileSync(page, `<!doctype html>
<html lang="en">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>EmbeddedCompiler: licences</title>
<style>
  :root { color-scheme: light dark; }
  body { margin: 24px; font: 14px/1.45 system-ui, sans-serif; }
  pre { white-space: pre-wrap; }
</style>
<h1>Licences</h1>
${sections.join('')}</html>
`);
