// Serves a folder as GitHub Pages does: below the address of the site, with no header that
// depends on the project, and with files that browsers keep for 10 minutes.

const fs = require('node:fs');
const http = require('node:http');
const path = require('node:path');

const types = {
    '.html': 'text/html; charset=utf-8',
    '.js': 'application/javascript; charset=utf-8',
    '.json': 'application/json; charset=utf-8',
    '.wasm': 'application/wasm',
};

// Returns the address, which ends with a slash, and functions to stop the server and to
// remove the files of this build, all but the pages, or put them back.
async function startStaticServer(folder)
{
    const prefix = '/EmbeddedCompiler/';
    let hasFiles = true;

    const server = http.createServer((request, response) =>
    {
        const {pathname} = new URL(request.url, 'http://localhost');
        const isPage = pathname.endsWith('/');
        const name = pathname.slice(prefix.length) + (isPage ? 'index.html' : '');
        const file = path.join(folder, name);
        const isServed = pathname.startsWith(prefix) && (hasFiles || isPage)
                         && fs.statSync(file, {throwIfNoEntry: false})?.isFile();

        if (!isServed)
        {
            response.writeHead(404).end();
            return;
        }

        response.writeHead(200, {
            'Cache-Control': 'max-age=600',
            'Content-Type': types[path.extname(file)] ?? 'application/octet-stream',
        });
        fs.createReadStream(file).pipe(response);
    });

    await new Promise(resolve => server.listen(0, '127.0.0.1', resolve));

    return {
        address: `http://localhost:${server.address().port}${prefix}`,
        setHasFiles(value) { hasFiles = value; },
        stop()
        {
            server.close();
            server.closeAllConnections();
        },
    };
}

module.exports = {startStaticServer};
