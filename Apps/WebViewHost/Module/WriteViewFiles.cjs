// Writes the list of headers for PackSysroot.cjs, and the arguments for WebCompiler:
// WriteViewFiles.cjs <settings> <list> <arguments>
//
// CMakeLists.txt beside this file makes the settings.

const fs = require('node:fs');
const path = require('node:path');

const [settingsFile, listFile, argumentsFile] = process.argv.slice(2);
const settings = JSON.parse(fs.readFileSync(settingsFile, 'utf8'));

// In the package, and where UnpackSysroot.js puts that.
const root = 'view';
const mounted = `/EmbeddedCompiler/${root}`;

// Of Emscripten's folders, those of the C and C++ libraries and its own API. The others
// are for libraries that the page does not have: SDL, OpenGL, X11 and so on.
const systemFolders = ['arpa', 'bits', 'c++', 'compat', 'emscripten', 'net', 'netinet',
                       'netpacket', 'sys', 'wasi'];

// Beside these folders are files of the libraries too, and those of any port that
// was ever used on this machine.
const systemFiles = ['include', 'lib/libc/musl/include', 'lib/libunwind/include']
    .map(folder => path.join(settings.emscripten, 'system', folder))
    .flatMap(folder => fs.readdirSync(folder, {withFileTypes: true}))
    .filter(entry => entry.isFile())
    .map(entry => entry.name);

// Translations of other processors' intrinsics, 5 MB for ARM's alone.
const isForeignIntrinsics = file => /^compat\/(arm_neon|\w+intrin)\.h$/.test(file);

const isHeader = file => /\.(h|hh|hpp|hxx|inl|inc|ipp|def)$/i.test(file);
const isForTests = file => /(^|\/)(tests?|testing|examples)\//i.test(file);

const isInside = (folder, file) =>
{
    const relative = path.relative(folder, file);
    return relative === '' || (!relative.startsWith('..') && !path.isAbsolute(relative));
};

const getFiles = folder => fs.readdirSync(folder, {recursive: true, withFileTypes: true})
    .filter(entry => !entry.isDirectory())
    .map(entry => path.relative(folder, path.join(entry.parentPath, entry.name)))
    .sort();

const packages = settings.packages.map(entry =>
{
    const split = entry.indexOf('=');
    return {name: entry.slice(0, split), folder: entry.slice(split + 1)};
});

// An include folder is named after the package it is in.
function getPackagedName(folder)
{
    const owner = packages.find(({folder: source}) => isInside(source, folder));

    if (!owner)
        throw new Error(`${folder} is in no package`);

    return path.posix.join(root, owner.name, path.relative(owner.folder, folder));
}

// eacp's modules share an include folder, and only some are in the page.
function isLinked(include, file)
{
    const hasModules = settings.modules.some(module => isInside(include, module));
    return !hasModules
           || settings.modules.some(module => isInside(module, path.join(include, file)));
}

const isSystemHeader = file =>
    (file.includes('/') ? systemFolders.includes(file.split('/')[0]) : systemFiles.includes(file))
    && !isForeignIntrinsics(file)
    && !/modulemap/.test(file);

const headers = path.join(settings.sysroot, 'include');
const lines = getFiles(headers)
    .filter(isSystemHeader)
    .map(file => `${root}/sysroot/include/${file}\t${path.join(headers, file)}`);

for (const include of settings.includes)
    lines.push(...getFiles(include)
        .filter(file => isHeader(file) && !isForTests(file) && isLinked(include, file))
        .map(file => `${getPackagedName(include)}/${file}\t${path.join(include, file)}`));

fs.writeFileSync(listFile, `${lines.join('\n')}\n`);

const compile = [
    ...settings.compile,
    `--sysroot=${mounted}/sysroot`,
    ...settings.definitions.map(definition => `-D${definition}`),
    ...settings.includes.map(include => `-I/EmbeddedCompiler/${getPackagedName(include)}`),
];

fs.writeFileSync(
    argumentsFile, `${JSON.stringify({compile, link: settings.link}, null, 4)}\n`);
