// node platform/web/serve.mjs [port]: serves the page, and build/web under /build/.
import { createServer } from 'node:http';
import { readFile } from 'node:fs/promises';
import { extname, join, normalize, sep } from 'node:path';
import { fileURLToPath } from 'node:url';

const page = fileURLToPath(new URL('.', import.meta.url));
const build = fileURLToPath(new URL('../../build/web/', import.meta.url));
const types = {
  '.html': 'text/html; charset=utf-8',
  '.js': 'text/javascript; charset=utf-8',
  '.wasm': 'application/wasm',
};
const port = Number(process.argv[2] ?? 8010);

createServer(async (request, response) => {
  try {
    const path = decodeURIComponent(new URL(request.url, 'http://localhost').pathname);
    const [root, name] = path.startsWith('/build/') ? [build, path.slice(7)] : [page, path.slice(1)];
    const file = normalize(join(root, name || 'index.html'));
    const type = types[extname(file)];
    if (!type || !file.startsWith(root.endsWith(sep) ? root : root + sep)) throw new Error('refused');
    const body = await readFile(file);
    response.writeHead(200, { 'Content-Type': type, 'Cache-Control': 'no-store' }).end(body);
  } catch {
    response.writeHead(404).end('Not found');
  }
}).listen(port, '127.0.0.1', () => console.log(`http://localhost:${port}`));
