// node platform/web/serve.mjs [port]: serves the page, build/web under /build/ and the installed game under /game/.
// Only this computer can reach it, and nothing can be changed through it.
import { createServer } from 'node:http';
import { open, readdir, readFile, stat } from 'node:fs/promises';
import { extname, resolve, sep } from 'node:path';
import { fileURLToPath } from 'node:url';

const page = fileURLToPath(new URL('.', import.meta.url));
const build = fileURLToPath(new URL('../../build/web/', import.meta.url));
const types = {
  '.html': 'text/html; charset=utf-8',
  '.js': 'text/javascript; charset=utf-8',
  '.wasm': 'application/wasm',
};
const port = Number(process.argv[2] ?? 8010);

// The game's folder, as the web build knows it.
async function findGame() {
  const settings = await readFile(`${build}CMakeCache.txt`, 'utf8').catch(() => '');
  return settings.match(/^CIV5_GAME_DIR:PATH=(.+?)\r?$/m)?.[1];
}

function inside(root, name) {
  const file = resolve(root, `./${name}`);
  const folder = resolve(root);
  if (file !== folder && !file.startsWith(folder + sep)) throw new Error('refused');
  return file;
}

// X-Kind is file, folder or none. A folder comes as JSON; a file as a whole, or the part in the Range header.
async function sendGame(request, response, name) {
  const game = await findGame();
  const path = game && inside(game, name);
  const info = path && (await stat(path, { bigint: true }).catch(() => null));
  const headers = { 'Cache-Control': 'no-store', 'X-Kind': !info ? 'none' : info.isDirectory() ? 'folder' : 'file' };
  if (info?.isFile()) Object.assign(headers, { 'X-Size': String(info.size), 'X-Modified': String(info.mtimeNs) });
  if (!info || request.method === 'HEAD') return response.writeHead(200, headers).end();
  if (info.isDirectory()) {
    const entries = await readdir(path, { withFileTypes: true });
    return response.writeHead(200, headers).end(JSON.stringify(entries.map((entry) => ({ name: entry.name, folder: entry.isDirectory() }))));
  }
  const [, first = 0, last = Number(info.size) - 1] = request.headers.range?.match(/^bytes=(\d+)-(\d+)$/) ?? [];
  const size = Math.max(0, Math.min(Number(last) + 1, Number(info.size)) - Number(first));
  const file = await open(path);
  try {
    const { buffer, bytesRead } = await file.read(Buffer.alloc(size), 0, size, Number(first));
    response.writeHead(200, headers).end(buffer.subarray(0, bytesRead));
  } finally {
    await file.close();
  }
}

createServer(async (request, response) => {
  try {
    // Other sites can't point their own name at this server.
    if (!/^(localhost|127\.0\.0\.1)(:\d+)?$/.test(request.headers.host) || !['GET', 'HEAD'].includes(request.method)) throw new Error('refused');
    const path = decodeURIComponent(new URL(request.url, 'http://localhost').pathname);
    if (path.startsWith('/game/')) return await sendGame(request, response, path.slice(6));
    const [root, name] = path.startsWith('/build/') ? [build, path.slice(7)] : [page, path.slice(1)];
    const file = inside(root, name || 'index.html');
    const type = types[extname(file)];
    if (!type) throw new Error('refused');
    const body = await readFile(file);
    response.writeHead(200, { 'Content-Type': type, 'Cache-Control': 'no-store' }).end(body);
  } catch {
    if (!response.headersSent) response.writeHead(404);
    response.end();
  }
}).listen(port, '127.0.0.1', () => console.log(`http://localhost:${port}`));
