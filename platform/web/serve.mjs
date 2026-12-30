// node platform/web/serve.mjs [port]: serves the page, build/web under /build/, and the Lua
// scripts and ICU data of the installed game under /game/. The game is found as CMake found it, or in CIV5_GAME_DIR.
import { createServer } from 'node:http';
import { readdir, readFile } from 'node:fs/promises';
import { extname, join, normalize, sep } from 'node:path';
import { fileURLToPath } from 'node:url';

const page = fileURLToPath(new URL('.', import.meta.url));
const build = fileURLToPath(new URL('../../build/web/', import.meta.url));
const cache = await readFile(join(build, 'CMakeCache.txt'), 'utf8').catch(() => '');
const game = process.env.CIV5_GAME_DIR ?? cache.match(/^CIV5_GAME_DIR:\w+=(.*?)\r?$/m)?.[1];
const icuData = 'Locale/icudt44l.dat';
const types = {
  '.html': 'text/html; charset=utf-8',
  '.js': 'text/javascript; charset=utf-8',
  '.wasm': 'application/wasm',
  '.db': 'application/octet-stream',
  '.dat': 'application/octet-stream',
};
const send = (response, type, body) =>
  response.writeHead(200, { 'Content-Type': type, 'Cache-Control': 'no-store' }).end(body);

async function maps() {
  const files = game ? await readdir(join(game, 'Assets/Maps')).catch(() => []) : [];
  return JSON.stringify(files.filter((name) => name.endsWith('.lua')).map((name) => name.slice(0, -4)));
}

// The folder a path is served from, and the rest of the path.
function locate(path) {
  if (path.startsWith('/build/')) return [build, path.slice(7)];
  if (path.startsWith('/game/Assets/') && game && path.endsWith('.lua')) return [normalize(join(game, 'Assets')), path.slice(13)];
  if (path === `/game/${icuData}` && game) return [normalize(game), icuData];
  return [page, path.slice(1)];
}

const port = Number(process.argv[2] ?? 8010);

createServer(async (request, response) => {
  try {
    const path = decodeURIComponent(new URL(request.url, 'http://localhost').pathname);
    if (path === '/maps') return send(response, 'application/json', await maps());
    const [root, name] = locate(path);
    const file = normalize(join(root, name || 'index.html'));
    const type = extname(file) === '.lua' ? 'text/plain' : types[extname(file)];
    if (!type || !file.startsWith(root.endsWith(sep) ? root : root + sep)) throw new Error('refused');
    send(response, type, await readFile(file));
  } catch {
    response.writeHead(404).end('Not found');
  }
}).listen(port, '127.0.0.1', () => console.log(`http://localhost:${port}`));
