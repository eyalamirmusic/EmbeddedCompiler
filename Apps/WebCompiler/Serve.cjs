// Serves a folder to this machine only: Serve.cjs <folder> [port]
//
// A file goes out compressed if there is a <file>.br that is not older than it.

const fs = require('node:fs');
const http = require('node:http');
const path = require('node:path');

const types = {
    '.css': 'text/css; charset=utf-8',
    '.html': 'text/html; charset=utf-8',
    '.js': 'text/javascript; charset=utf-8',
    '.json': 'application/json',
    '.wasm': 'application/wasm',
};

const root = path.resolve(process.argv[2]);
const port = Number(process.argv[3] ?? 8080);

const getFileStatus = file =>
{
    const status = fs.statSync(file, {throwIfNoEntry: false});
    return status?.isFile() ? status : null;
};

function findFile(address)
{
    const name = decodeURIComponent(new URL(address, 'http://localhost').pathname);
    const file = path.join(root, name.endsWith('/') ? `${name}index.html` : name);

    return file.startsWith(root + path.sep) ? file : null;
}

function serve(request, response)
{
    const file = findFile(request.url);
    const status = file && getFileStatus(file);

    if (!status)
    {
        response.writeHead(404).end();
        return;
    }

    const compressed = getFileStatus(`${file}.br`);
    const accepted = /\bbr\b/.test(request.headers['accept-encoding']);
    const useCompressed = accepted && compressed && compressed.mtimeMs >= status.mtimeMs;
    const tag = `"${status.size}-${status.mtimeMs}${useCompressed ? '-br' : ''}"`;

    // The browser asks every time whether its copy is still the latest.
    const headers = {'Cache-Control': 'no-cache', 'ETag': tag, 'Vary': 'Accept-Encoding'};

    if (request.headers['if-none-match'] === tag)
    {
        response.writeHead(304, headers).end();
        return;
    }

    if (useCompressed)
        headers['Content-Encoding'] = 'br';

    response.writeHead(200, {
        ...headers,
        'Content-Type': types[path.extname(file)] ?? 'application/octet-stream',
        'Content-Length': (useCompressed ? compressed : status).size,
    });

    if (request.method === 'HEAD')
        response.end();
    else
        fs.createReadStream(useCompressed ? `${file}.br` : file)
            .on('error', () => response.destroy())
            .pipe(response);
}

const server = http.createServer((request, response) =>
{
    try
    {
        serve(request, response);
    }
    catch
    {
        response.writeHead(400).end();
    }
});

// Port 0 asks for any that is free.
server.listen(port, '127.0.0.1',
              () => console.log(`http://localhost:${server.address().port}/`));
