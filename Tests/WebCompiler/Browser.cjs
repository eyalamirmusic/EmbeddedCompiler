// Drives Chrome through its DevTools protocol, with a profile that is deleted afterwards.

const childProcess = require('node:child_process');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const {setTimeout: sleep} = require('node:timers/promises');

async function waitFor(check, description, timeout = 60_000)
{
    const end = Date.now() + timeout;

    while (Date.now() < end)
    {
        const value = await check();

        if (value)
            return value;

        await sleep(20);
    }

    throw new Error(`Timed out waiting for ${description}`);
}

class Browser
{
    // Returns a browser with one empty page.
    static async start(executable, options = ['--disable-gpu'])
    {
        const browser = new Browser();
        browser.profile = fs.mkdtempSync(path.join(os.tmpdir(), 'WebCompilerPage-'));
        browser.process = childProcess.spawn(executable, [
            '--headless=new',
            '--remote-debugging-port=0',
            `--user-data-dir=${browser.profile}`,
            '--no-first-run',
            ...options,
            'about:blank',
        ], {stdio: 'ignore'});
        browser.exited = new Promise(resolve =>
        {
            browser.process.on('exit', resolve);
            browser.process.on('error', resolve);
        });

        try
        {
            await browser.connect();
        }
        catch (error)
        {
            await browser.close();
            throw error;
        }

        return browser;
    }

    async connect()
    {
        const portFile = path.join(this.profile, 'DevToolsActivePort');
        const port = await waitFor(
            () => fs.existsSync(portFile) && fs.readFileSync(portFile, 'utf8').split('\n')[0],
            'Chrome to start');
        const pages = await (await fetch(`http://127.0.0.1:${port}/json/list`)).json();

        this.replies = new Map();
        this.lastId = 0;
        this.socket = new WebSocket(pages.find(page => page.type === 'page').webSocketDebuggerUrl);
        this.socket.onmessage = ({data}) => this.receive(JSON.parse(data));
        this.socket.onclose = () =>
            this.replies.forEach(({reject}) => reject(new Error('Chrome has ended')));

        await new Promise((resolve, reject) =>
        {
            this.socket.onopen = resolve;
            this.socket.onerror = reject;
        });
    }

    receive({id, result, error})
    {
        const reply = this.replies.get(id);
        this.replies.delete(id);

        if (error)
            reply?.reject(new Error(error.message));
        else
            reply?.resolve(result);
    }

    send(method, params = {})
    {
        const id = ++this.lastId;

        return new Promise((resolve, reject) =>
        {
            this.replies.set(id, {resolve, reject});
            this.socket.send(JSON.stringify({id, method, params}));
        });
    }

    async evaluate(expression)
    {
        const {result, exceptionDetails} = await this.send(
            'Runtime.evaluate', {expression, returnByValue: true, awaitPromise: true});

        if (exceptionDetails)
            throw new Error(exceptionDetails.exception?.description ?? exceptionDetails.text);

        return result.value;
    }

    async close()
    {
        this.process.kill();
        await this.exited;
        await waitFor(() => this.removeProfile(), 'Chrome\'s profile to be removed');
    }

    // Chrome's other processes can still write to it for a moment.
    removeProfile()
    {
        try
        {
            fs.rmSync(this.profile, {recursive: true, force: true});
            return true;
        }
        catch
        {
            return false;
        }
    }
}

module.exports = {Browser, waitFor};
