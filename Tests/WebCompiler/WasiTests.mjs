// Runs programs that the WebAssembly compiler makes with the page's own WASI, under node:
// WasiTests.mjs <WebCompiler.js> <WebCompiler.sysroot>

import assert from 'node:assert/strict';
import fs from 'node:fs';
import {createRequire} from 'node:module';
import path from 'node:path';
import test from 'node:test';

import {createWasi} from '../../Apps/WebCompiler/WasmJob/Wasi.js';

const createWebCompiler = createRequire(import.meta.url)(path.resolve(process.argv[2]));
const sysroot = Uint8Array.from(fs.readFileSync(process.argv[3])).buffer;

async function build(source)
{
    const errors = [];
    const compiler = await createWebCompiler({sysroot, printErr: line => errors.push(line)});
    compiler.FS.writeFile('main.cpp', source);

    const exitCode = compiler.callMain(['c++', '-s', 'main.cpp', '-o', 'main.wasm']);

    // Emscripten makes the job's exit code that of node as well.
    process.exitCode = undefined;

    assert.equal(exitCode, 0, errors.join('\n'));
    return WebAssembly.compile(compiler.FS.readFile('main.wasm'));
}

async function run(source, {input = '', ...options} = {})
{
    const module = await build(source);
    const writes = {stdout: [], stderr: []};
    const wasi = createWasi({
        ...options,
        stdin: new TextEncoder().encode(input),
        write: (stream, bytes) => writes[stream].push(Buffer.from(bytes)),
    });
    const instance = await WebAssembly.instantiate(module, wasi.getImports(module));

    return {
        exitCode: wasi.run(instance),
        out: Buffer.concat(writes.stdout).toString(),
        errors: Buffer.concat(writes.stderr).toString(),
        writes,
    };
}

test('passes on output, errors and the exit code', async () =>
{
    const {exitCode, out, errors} = await run(`
#include <iostream>

int main()
{
    std::cout << "h\\u00e9llo\\n";
    std::cerr << "failed\\n";
    return 3;
}
`);

    assert.deepEqual({exitCode, out, errors}, {exitCode: 3, out: 'h\u00e9llo\n', errors: 'failed\n'});
});

test('exits from within a function', async () =>
{
    const {exitCode, out} = await run(`
#include <cstdlib>
#include <iostream>

void leave() { std::exit(7); }

int main()
{
    std::cout << "before";
    leave();
}
`);

    assert.deepEqual({exitCode, out}, {exitCode: 7, out: 'before'});
});

test('writes each line at once', async () =>
{
    const {writes} = await run(`
#include <cstdio>

int main()
{
    std::printf("one\\n");
    std::printf("two\\n");
}
`);

    assert.deepEqual(writes.stdout.map(String), ['one\n', 'two\n']);
});

test('reads input to its end', async () =>
{
    const line = 'x'.repeat(5000);
    const {out} = await run(`
#include <iostream>
#include <string>

int main()
{
    auto line = std::string {};

    while (std::getline(std::cin, line))
        std::cout << line.size() << '\\n';
}
`, {input: `${line}\n\n${line}y`});

    assert.equal(out, '5000\n0\n5001\n');
});

test('has arguments and an environment', async () =>
{
    const {out} = await run(`
#include <cstdlib>
#include <iostream>

int main(int argc, char** argv)
{
    for (auto index = 0; index < argc; ++index)
        std::cout << '[' << argv[index] << ']';

    std::cout << std::getenv("NAME");
}
`, {args: ['main', 'two words', ''], environment: {OTHER: '1', NAME: 'v\u00e4lue'}});

    assert.equal(out, '[main][two words][]v\u00e4lue');
});

test('has clocks and random numbers', async () =>
{
    const {out} = await run(`
#include <chrono>
#include <iostream>
#include <random>

int main()
{
    const auto start = std::chrono::steady_clock::now();
    auto device = std::random_device {};
    const auto first = device();
    auto differs = false;

    for (auto index = 0; index < 100; ++index)
        differs = differs || device() != first;

    std::cout << differs << ' ' << (std::chrono::steady_clock::now() >= start) << ' '
              << std::chrono::duration_cast<std::chrono::seconds>(
                     std::chrono::system_clock::now().time_since_epoch())
                     .count();
}
`);
    const [differs, isSteady, time] = out.split(' ').map(Number);

    assert.deepEqual([differs, isSteady], [1, 1]);
    assert.ok(Math.abs(time - Date.now() / 1000) < 60);
});

test('runs programs that ask for files, without giving them any', async () =>
{
    const {exitCode, out} = await run(`
#include <fstream>
#include <iostream>

int main()
{
    std::cout << std::ifstream {"/file"}.is_open() << std::ofstream {"file"}.is_open();
}
`);

    assert.deepEqual({exitCode, out}, {exitCode: 0, out: '00'});
});

test('throws what ends a program that crashes', async () =>
{
    await assert.rejects(run('int main() { __builtin_trap(); }'), WebAssembly.RuntimeError);
});
