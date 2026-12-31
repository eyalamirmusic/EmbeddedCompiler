// Tests the page in Chrome: PageTests.cjs <chrome> <folder of the page, or its address>

const assert = require('node:assert/strict');
const test = require('node:test');
const {setTimeout: sleep} = require('node:timers/promises');
const {Browser, waitFor} = require('./Browser.cjs');
const {startServer} = require('./Server.cjs');
const {slowSource} = require('./SlowSource.cjs');

const [chrome, page] = process.argv.slice(2);

let server = null;
let browser = null;
let address = page;

const getText = id => browser.evaluate(`document.getElementById('${id}').textContent`);
const click = id => browser.evaluate(`document.getElementById('${id}').click()`);
const isEnabled = id => browser.evaluate(`document.getElementById('${id}')?.disabled === false`);

const waitForStatus = pattern => waitFor(
    async () => pattern.test(await getText('status')), `the status ${pattern}`);

async function open()
{
    await browser.send('Page.navigate', {url: address});
    await waitFor(() => isEnabled('run'), 'the compiler to load');
}

async function start(source, input = '')
{
    await browser.evaluate(`
        document.getElementById('source').value = ${JSON.stringify(source)};
        document.getElementById('input').value = ${JSON.stringify(input)};
        document.getElementById('run').click();
    `);
}

async function waitForEnd()
{
    await waitFor(() => isEnabled('run'), 'the run to end');

    // The log shows output a little later.
    await sleep(100);

    return {status: await getText('status'), output: await getText('output')};
}

async function run(source, input)
{
    await start(source, input);
    return waitForEnd();
}

async function checkRuns()
{
    const {status, output} = await run(
        '#include <iostream>\nint main() { std::cout << "works\\n"; }\n');

    assert.equal(output, 'works\n');
    assert.match(status, /exit code 0/);
}

test.before(async () =>
{
    if (!/^https?:/.test(page))
    {
        server = await startServer(page);
        address = server.address;
    }

    browser = await Browser.start(chrome);
});

test.after(async () =>
{
    server?.stop();
    await browser?.close();
});

test('downloads the compiler, and later takes it from the cache', async () =>
{
    await open();
    assert.match(await getText('status'), /from the server/);

    await open();
    assert.match(await getText('status'), /from this browser's cache/);
    await checkRuns();
});

test('runs the example', async () =>
{
    await open();
    await click('run');

    const {status, output} = await waitForEnd();
    assert.equal(output, 'Hello, browser!\nHello, world!\n');
    assert.match(status, /exit code 0/);
});

test('passes input, errors and the exit code', async () =>
{
    const {status, output} = await run(`
#include <iostream>

int main()
{
    auto a = 0;
    auto b = 0;
    std::cin >> a >> b;
    std::cerr << a + b << '\\n';
    return 3;
}
`, '20 22');

    assert.equal(output, '42\n');
    assert.match(status, /exit code 3/);
});

test('runs a program that catches exceptions', async () =>
{
    const {output} = await run(`
#include <iostream>
#include <stdexcept>

int main()
{
    try
    {
        throw std::runtime_error {"thrown"};
    }
    catch (const std::exception& error)
    {
        std::cout << "caught " << error.what() << '\\n';
    }
}
`);

    assert.equal(output, 'caught thrown\n');
});

test('shows output as text', async () =>
{
    const {output} = await run(
        '#include <cstdio>\nint main() { std::puts("<b id=\\"injected\\">bold</b>"); }\n');

    assert.equal(output, '<b id="injected">bold</b>\n');
    assert.equal(await browser.evaluate('document.getElementById("injected")'), null);
});

test('shows errors in the source', async () =>
{
    const {status, output} = await run('int main() { return missing; }\n');

    assert.match(output, /^main\.cpp:1:21: error: use of undeclared identifier 'missing'\n/);
    assert.match(status, /^Compilation failed with exit code 1 /);
});

test('stops a program that does not end', async () =>
{
    await start(`
#include <iostream>

int main()
{
    std::cout << "started\\n";

    while (true)
    {
    }
}
`);
    await waitFor(async () => await getText('output') === 'started\n', 'output');
    await click('stop');

    assert.match((await waitForEnd()).status, /stopped after/);
    await checkRuns();
});

test('stops a program that writes without an end', async () =>
{
    await start('#include <cstdio>\nint main() { while (true) std::puts("again"); }\n');
    await waitFor(async () => (await getText('output')).length > 100_000, 'output');
    await click('stop');

    const {status, output} = await waitForEnd();
    assert.match(status, /stopped after/);
    assert.ok(output.length <= 600_000);
    await checkRuns();
});

test('stops a compilation', async () =>
{
    await start(slowSource);
    await waitForStatus(/^Compiling/);
    await sleep(500);
    await click('stop');

    assert.match((await waitForEnd()).status, /^Stopped while compiling/);
    await checkRuns();
});

test('says when the stack of the browser is used up', async () =>
{
    const compilation = await run(`
template <int depth>
struct Nested
{
    static constexpr int value = Nested<depth - 1>::value + 1;
};

template <>
struct Nested<0>
{
    static constexpr int value = 0;
};

static_assert(Nested<100000>::value == 100000);

int main() {}
`);

    // clang itself stops at 1024 levels, if the stack is enough for as many.
    assert.match(compilation.output, /used all of the browser's stack|exceeded maximum depth/);

    const execution = await run(`
int descend(int depth)
{
    volatile auto next = depth + 1;
    return descend(next) + next;
}

int main() { return descend(0); }
`);

    assert.match(execution.status, /The program crashed/);
    await checkRuns();
});
