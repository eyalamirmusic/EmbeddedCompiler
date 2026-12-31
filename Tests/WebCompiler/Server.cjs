// Starts Serve.cjs for the tests of the pages.

const childProcess = require('node:child_process');
const path = require('node:path');

// Returns its address, which ends with a slash, and a function to stop it.
async function startServer(folder)
{
    const script = path.join(__dirname, '../../Apps/WebCompiler/Serve.cjs');
    const server = childProcess.spawn(process.execPath, [script, folder, '0'],
                                      {stdio: ['ignore', 'pipe', 'inherit']});

    const address = await new Promise((resolve, reject) =>
    {
        server.stdout.once('data', data => resolve(String(data).trim()));
        server.once('exit', () => reject(new Error('The server did not start')));
    });

    return {address, stop: () => server.kill()};
}

module.exports = {startServer};
