// Runs the WebAssembly compiler, and the programs it makes, under node:
// WebCompilerTests.cjs <WebCompiler.js> <WebCompiler.sysroot>

const assert = require('node:assert/strict');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const test = require('node:test');
const {WASI} = require('node:wasi');

const createWebCompiler = require(path.resolve(process.argv[2]));

// One buffer for all instances, as a page would have it.
const sysroot = Uint8Array.from(fs.readFileSync(process.argv[3])).buffer;

const source = `
struct Shape
{
    virtual int area() const = 0;
};

struct Square final : Shape
{
    explicit Square(int sideToUse) : side(sideToUse) {}
    int area() const override { return side * side; }
    int side;
};

template <typename T>
T twice(T value)
{
    return value + value;
}

extern "C" int answer(int side)
{
    const auto square = Square {side};
    const Shape& shape = square;
    return twice(shape.area());
}
`;

// Every job gets an instance of its own.
async function run(args, files = {}, output = null)
{
    const out = [];
    const errors = [];
    const compiler = await createWebCompiler({
        sysroot,
        print: line => out.push(line),
        printErr: line => errors.push(line),
    });

    for (const [name, content] of Object.entries(files))
        compiler.FS.writeFile(name, content);

    const exitCode = compiler.callMain(args);

    // Emscripten makes the job's exit code that of node as well.
    process.exitCode = undefined;

    return {
        exitCode,
        out: out.join('\n'),
        errors: errors.join('\n'),
        output: output && exitCode === 0 ? compiler.FS.readFile(output) : null,
    };
}

function checkIsWasm(bytes)
{
    assert.deepEqual([...bytes.slice(0, 4)], [0x00, 0x61, 0x73, 0x6d]);
}

async function compile(...options)
{
    const result = await run(
        ['c++', ...options, '-c', 'a.cpp', '-o', 'a.o'], {'a.cpp': source}, 'a.o');

    assert.equal(result.exitCode, 0, result.errors);
    checkIsWasm(result.output);

    return result.output;
}

async function buildProgram(content, ...options)
{
    const result = await run(
        ['c++', ...options, 'main.cpp', '-o', 'main.wasm'], {'main.cpp': content}, 'main.wasm');

    assert.equal(result.exitCode, 0, result.errors);
    assert.equal(result.errors, '');
    checkIsWasm(result.output);

    return result.output;
}

// node's WASI takes the program's streams as files.
async function runProgram(module, input = '')
{
    const folder = fs.mkdtempSync(path.join(os.tmpdir(), 'WebCompilerTests-'));
    const [stdin, stdout, stderr] = ['in', 'out', 'errors'].map(name => path.join(folder, name));
    fs.writeFileSync(stdin, input);

    const streams = [fs.openSync(stdin, 'r'), fs.openSync(stdout, 'w'), fs.openSync(stderr, 'w')];

    try
    {
        const wasi = new WASI({
            version: 'preview1',
            args: ['main.wasm'],
            stdin: streams[0],
            stdout: streams[1],
            stderr: streams[2],
        });
        const {instance} = await WebAssembly.instantiate(module, wasi.getImportObject());
        const exitCode = wasi.start(instance);

        return {
            exitCode,
            out: fs.readFileSync(stdout, 'utf8'),
            errors: fs.readFileSync(stderr, 'utf8'),
        };
    }
    finally
    {
        streams.forEach(stream => fs.closeSync(stream));
        fs.rmSync(folder, {recursive: true});
    }
}

async function checkProgram(content, expected, {options = [], input = ''} = {})
{
    const result = await runProgram(await buildProgram(content, ...options), input);
    assert.deepEqual(result, {exitCode: 0, out: '', errors: '', ...expected});
}

async function checkAnswer(module)
{
    checkIsWasm(module);

    const {instance} = await WebAssembly.instantiate(module);
    assert.equal(instance.exports.answer(3), 18);
}

test('prints the versions of clang and lld', async () =>
{
    const result = await run(['--version']);

    assert.equal(result.exitCode, 0, result.errors);
    assert.match(result.out, /clang version \d+/);
    assert.match(result.out, /LLD \d+/);
});

test('clang prints its own version and target', async () =>
{
    const result = await run(['c++', '--version']);

    assert.equal(result.exitCode, 0, result.errors);
    assert.match(result.out, /clang version \d+/);
    assert.match(result.out, /Target: wasm32-(unknown-)?wasip1/);
});

test('wasm-ld prints its version', async () =>
{
    const result = await run(['ld', '--version']);

    assert.equal(result.exitCode, 0, result.errors);
    assert.match(result.out, /LLD \d+/);
});

test('compiles and links a module that runs', async () =>
{
    const object = await compile('-O2');
    const result = await run(
        ['ld', '--no-entry', '--export-all', 'a.o', '-o', 'a.wasm'], {'a.o': object}, 'a.wasm');

    assert.equal(result.exitCode, 0, result.errors);
    await checkAnswer(result.output);
});

test('compiles and links in one job', async () =>
{
    const result = await run(
        ['c++', '-O2', '-nostdlib', '-Wl,--no-entry,--export-all', 'a.cpp', '-o', 'a.wasm'],
        {'a.cpp': source},
        'a.wasm');

    assert.equal(result.exitCode, 0, result.errors);
    await checkAnswer(result.output);
});

test('reports errors in the source', async () =>
{
    const result = await run(['c++', '-c', 'a.cpp'], {'a.cpp': 'int broken = missing;\n'});

    assert.equal(result.exitCode, 1);
    assert.match(result.errors, /^a\.cpp:1:14: error: use of undeclared identifier 'missing'/);
    assert.doesNotMatch(result.errors, /\x1b/);
});

test('uses colours when asked to', async () =>
{
    const result = await run(
        ['c++', '-fcolor-diagnostics', '-c', 'a.cpp'], {'a.cpp': 'int broken = missing;\n'});

    assert.equal(result.exitCode, 1);
    assert.match(result.errors, /\x1b/);
});

test('reports undefined symbols', async () =>
{
    const result = await run(
        ['c++', 'main.cpp', '-o', 'main.wasm'],
        {'main.cpp': 'int missing(int);\nint main() { return missing(1); }\n'});

    assert.notEqual(result.exitCode, 0);
    assert.match(result.errors, /wasm-ld: error: .*undefined symbol: missing\(int\)/);
    assert.doesNotMatch(result.errors, /\x1b/);
});

const wordCount = `
#include <algorithm>
#include <iostream>
#include <map>
#include <string>
#include <vector>

int main()
{
    auto words = std::vector<std::string> {"pear", "apple", "fig", "apple"};
    std::sort(words.begin(), words.end());

    auto counts = std::map<std::string, int> {};

    for (const auto& word: words)
        ++counts[word];

    for (const auto& [word, count]: counts)
        std::cout << word << ' ' << count << std::endl;
}
`;

test('builds a program that uses the C++ library', async () =>
    checkProgram(wordCount, {out: 'apple 2\nfig 1\npear 1\n'}));

// clang plans a run of wasm-opt only for optimised programs.
test('builds an optimised program', async () =>
    checkProgram(wordCount, {out: 'apple 2\nfig 1\npear 1\n'}, {options: ['-O2']}));

test('builds a C program', async () =>
{
    const result = await run(
        ['cc', 'main.c', '-o', 'main.wasm'],
        {'main.c': '#include <stdio.h>\nint main(void) { printf("%.2f\\n", 1.5); return 0; }\n'},
        'main.wasm');

    assert.equal(result.exitCode, 0, result.errors);
    assert.equal((await runProgram(result.output)).out, '1.50\n');
});

test('builds a program that reads its input', async () =>
    checkProgram(`
#include <iostream>
#include <string>

int main()
{
    auto sum = 0;
    auto value = 0;

    while (std::cin >> value)
        sum += value;

    std::cout << "sum " << sum << '\\n';
}
`, {out: 'sum 42\n'}, {input: '10 20\n12\n'}));

test('passes on the exit code and error output of a program', async () =>
    checkProgram(`
#include <iostream>

int main()
{
    std::cerr << "failed\\n";
    return 3;
}
`, {exitCode: 3, errors: 'failed\n'}));

test('gives a program more stack than lld does', async () =>
    checkProgram(`
#include <iostream>

int main()
{
    volatile int numbers[500000];
    numbers[0] = 1;
    numbers[499999] = 2;
    std::cout << numbers[0] + numbers[499999] << '\\n';
}
`, {out: '3\n'}));

const throwing = `
#include <iostream>
#include <stdexcept>
#include <vector>

struct Guard
{
    ~Guard() { std::cout << "unwound\\n"; }
};

void fail()
{
    const auto guard = Guard {};
    throw std::runtime_error {"thrown here"};
}

int main()
{
    try
    {
        fail();
    }
    catch (const std::exception& error)
    {
        std::cout << "caught " << error.what() << '\\n';
    }

    try
    {
        // From inside the shipped library.
        std::cout << std::vector<int> {}.at(1);
    }
    catch (const std::out_of_range&)
    {
        std::cout << "out of range\\n";
    }
}
`;

test('builds a program that catches exceptions', async () =>
    checkProgram(throwing, {out: 'unwound\ncaught thrown here\nout of range\n'}));

test('builds an optimised program that catches exceptions', async () =>
    checkProgram(throwing,
                 {out: 'unwound\ncaught thrown here\nout of range\n'},
                 {options: ['-O2']}));

test('builds a program without exceptions', async () =>
{
    await checkProgram(wordCount,
                       {out: 'apple 2\nfig 1\npear 1\n'},
                       {options: ['-fno-exceptions']});

    const result = await run(
        ['c++', '-fno-exceptions', 'main.cpp', '-o', 'main.wasm'], {'main.cpp': throwing});

    assert.equal(result.exitCode, 1);
    assert.match(result.errors, /error: cannot use 'throw' with exceptions disabled/);
});
