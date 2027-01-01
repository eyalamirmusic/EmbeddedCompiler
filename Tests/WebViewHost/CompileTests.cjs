// Checks that Views compile, and that the page has what they use, without running any:
// CompileTests.cjs <folder of the site> <Views.cpp>

const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const test = require('node:test');
const {ViewCompiler} = require('./ViewCompiler.cjs');

const [site, views] = process.argv.slice(2);
const compiler = new ViewCompiler(site);

// What the page's loader gives a side module itself.
const loaderNames = ['__memory_base', '__table_base'];

const page = new WebAssembly.Module(fs.readFileSync(path.join(site, 'WebViewHost.wasm')));

// The page's own module imports only from JavaScript, which side modules can use as well.
const pageNames = new Set([
    ...WebAssembly.Module.exports(page),
    ...WebAssembly.Module.imports(page),
].map(({name}) => name));

async function checkFits(source)
{
    const view = new WebAssembly.Module(await compiler.build(source));
    const exported = WebAssembly.Module.exports(view).map(({name}) => name);
    const missing = WebAssembly.Module.imports(view)
        .map(({name}) => name)
        .filter(name => !pageNames.has(name) && !loaderNames.includes(name));

    assert.ok(exported.includes('eacpReloadableTable'));
    assert.deepEqual(missing, []);
}

test('the page has all that the demo\'s view uses', async () =>
    checkFits(fs.readFileSync(views)));

test('the page has what a view uses of the C++ library', async () => checkFits(`
#include <eacp/Core/Plugins/ReloadableEntry.h>
#include <eacp/Graphics/Graphics.h>

#include <cmath>
#include <functional>
#include <iostream>
#include <map>
#include <sstream>
#include <stdexcept>

namespace
{
struct WordsView final : eacp::Graphics::View
{
    WordsView()
    {
        auto stream = std::istringstream {"pear apple fig apple"};
        auto word = std::string {};

        while (stream >> word)
            ++counts[word];

        if (counts.empty())
            throw std::runtime_error {"no words"};

        std::cout << std::to_string(std::sin(1.f)) << counts.size() << std::endl;
    }

    void paint(eacp::Graphics::Context&) override { onPaint(); }

    std::map<std::string, int> counts;
    std::function<void()> onPaint = [] {};
};

eacp::Graphics::View* makeView()
{
    return new WordsView;
}
}

EACP_RELOADABLE(makeView)
`));

// Those of C++20, and some of C, POSIX and Emscripten.
const libraryHeaders = [
    'algorithm', 'any', 'array', 'atomic', 'barrier', 'bit', 'bitset', 'charconv', 'chrono',
    'codecvt', 'compare', 'complex', 'concepts', 'condition_variable', 'coroutine', 'deque',
    'exception', 'execution', 'filesystem', 'format', 'forward_list', 'fstream', 'functional',
    'future', 'initializer_list', 'iomanip', 'iostream', 'iterator', 'latch', 'limits', 'list',
    'locale', 'map', 'memory', 'memory_resource', 'mutex', 'new', 'numbers', 'numeric',
    'optional', 'queue', 'random', 'ranges', 'ratio', 'regex', 'scoped_allocator', 'semaphore',
    'set', 'shared_mutex', 'source_location', 'span', 'sstream', 'stack', 'stdexcept',
    'stop_token', 'string', 'string_view', 'strstream', 'syncstream', 'system_error', 'thread',
    'tuple', 'type_traits', 'typeindex', 'typeinfo', 'unordered_map', 'unordered_set',
    'utility', 'valarray', 'variant', 'vector', 'version',
    'assert.h', 'ctype.h', 'dirent.h', 'errno.h', 'fcntl.h', 'inttypes.h', 'math.h',
    'pthread.h', 'signal.h', 'stdio.h', 'stdlib.h', 'string.h', 'sys/socket.h', 'sys/stat.h',
    'sys/types.h', 'time.h', 'unistd.h', 'wchar.h', 'wasm_simd128.h', 'emscripten.h',
];

// The umbrella headers of what the page links.
const eacpHeaders = ['eacp/Core/Core.h', 'eacp/Graphics/Graphics.h', 'eacp/GPU/GPU.h'];

test('the package has the headers of the libraries', async () =>
{
    const source = [...libraryHeaders, ...eacpHeaders]
        .map(header => `#include <${header}>\n`).join('');

    await compiler.compile(source);
});
