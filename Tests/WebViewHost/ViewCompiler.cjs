// Compiles Views under node as a page would: with WebCompiler, WebView.sysroot and
// WebViewArguments.json, all from the folder of the site.

const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');

class ViewCompiler
{
    constructor(site)
    {
        const readBuffer = name => Uint8Array.from(fs.readFileSync(path.join(site, name))).buffer;

        this.create = require(path.resolve(site, 'WebCompiler.js'));
        this.sysroot = ['WebCompiler.sysroot', 'WebView.sysroot'].map(readBuffer);
        this.arguments = JSON.parse(
            fs.readFileSync(path.join(site, 'WebViewArguments.json'), 'utf8'));
    }

    async run(args, files, output)
    {
        const errors = [];
        const compiler = await this.create({
            sysroot: this.sysroot,
            print: line => errors.push(line),
            printErr: line => errors.push(line),
        });

        for (const [name, content] of Object.entries(files))
            compiler.FS.writeFile(name, content);

        const exitCode = compiler.callMain(args);

        // Emscripten makes the job's exit code that of node as well.
        process.exitCode = undefined;

        assert.equal(exitCode, 0, errors.join('\n'));
        return output && compiler.FS.readFile(output);
    }

    async compile(source)
    {
        return this.run([...this.arguments.compile, 'View.cpp', '-o', 'View.o'],
                        {'View.cpp': source}, 'View.o');
    }

    // Returns the side module.
    async build(source)
    {
        return this.run([...this.arguments.link, 'View.o', '-o', 'View.wasm'],
                        {'View.o': await this.compile(source)}, 'View.wasm');
    }
}

module.exports = {ViewCompiler};
