#!/usr/bin/env node
// Serves the browser build on this computer (docs/porting.md):
//
//     node web/serve.mjs [--port 8080] [--host 127.0.0.1] FOLDER
//
// FOLDER holds heroes3.html, .js and .wasm and, if
// tools/package_web_data.py put it there, the game's data/. The page
// reads the data in pieces with range requests, which this server answers
// (Python's http.server does not). Links in FOLDER are followed, so a
// package made with --link serves the installation in place.
import { createReadStream, promises as fs } from 'node:fs';
import { createServer } from 'node:http';
import path from 'node:path';
import { pathToFileURL } from 'node:url';

const kTypes = {
  '.html': 'text/html; charset=utf-8',
  '.js': 'text/javascript; charset=utf-8',
  '.mjs': 'text/javascript; charset=utf-8',
  '.json': 'application/json',
  '.wasm': 'application/wasm',
  '.replay': 'text/plain; charset=utf-8',
  '.txt': 'text/plain; charset=utf-8',
};

// A request's file under root, or null if the path leaves it.
function fileFor(root, url) {
  let relative;
  try {
    relative = decodeURIComponent(new URL(url, 'http://host').pathname);
  } catch {
    return null;
  }
  const file = path.join(root, path.normalize(relative));
  return file === root || file.startsWith(root + path.sep) ? file : null;
}

export function serve(root, { port = 0, host = '127.0.0.1' } = {}) {
  root = path.resolve(root);
  const server = createServer(async (request, response) => {
    let file = fileFor(root, request.url);
    let status;
    try {
      if (!file) throw Object.assign(new Error(), { code: 'ENOENT' });
      status = await fs.stat(file);
      if (status.isDirectory()) {
        file = path.join(file, 'index.html');
        status = await fs.stat(file);
      }
    } catch {
      response.writeHead(404, { 'Content-Type': 'text/plain' });
      response.end('not found\n');
      return;
    }
    const headers = {
      'Content-Type': kTypes[path.extname(file).toLowerCase()] || 'application/octet-stream',
      'Accept-Ranges': 'bytes',
      'Cache-Control': 'no-cache',
    };
    const size = status.size;
    const range = /^bytes=(\d*)-(\d*)$/.exec(request.headers.range || '');
    let start = 0;
    let end = size - 1;
    if (range && (range[1] || range[2])) {
      if (range[1]) {
        start = Number(range[1]);
        if (range[2]) end = Math.min(Number(range[2]), size - 1);
      } else {
        start = Math.max(0, size - Number(range[2]));
      }
      if (start > end || start >= size) {
        response.writeHead(416, { 'Content-Range': `bytes */${size}` });
        response.end();
        return;
      }
      headers['Content-Range'] = `bytes ${start}-${end}/${size}`;
      headers['Content-Length'] = end - start + 1;
      response.writeHead(206, headers);
    } else {
      headers['Content-Length'] = size;
      response.writeHead(200, headers);
    }
    if (request.method === 'HEAD' || size === 0) {
      response.end();
      return;
    }
    createReadStream(file, { start, end }).on('error', () => response.destroy()).pipe(response);
  });
  return new Promise((resolve, reject) => {
    server.once('error', reject);
    server.listen(port, host, () => resolve(server));
  });
}

if (import.meta.url === pathToFileURL(process.argv[1]).href) {
  const args = process.argv.slice(2);
  let port = 8080;
  let host = '127.0.0.1';
  let root = null;
  for (let i = 0; i < args.length; i++) {
    if (args[i] === '--port') port = Number(args[++i]);
    else if (args[i] === '--host') host = args[++i];
    else root = args[i];
  }
  if (!root) {
    console.error('usage: node web/serve.mjs [--port 8080] [--host 127.0.0.1] FOLDER');
    process.exit(2);
  }
  const server = await serve(root, { port, host });
  const address = server.address();
  console.log(`http://${address.address}:${address.port}/heroes3.html`);
}
