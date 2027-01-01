// The files a program sees in the browser: the installed game, read from the local server, and what it writes itself,
// which stays in memory. Reading waits for the server, so this only works in a worker.
export const GAME = 'C:/Civ5';

const WHOLE = 1 << 20; // smaller files are read at once
const PART = 1 << 18;

function ask(method, path, range) {
  const request = new XMLHttpRequest();
  request.open(method, `game/${path.split('/').map(encodeURIComponent).join('/')}`, false);
  if (range) request.setRequestHeader('Range', `bytes=${range[0]}-${range[1] - 1}`);
  request.responseType = 'arraybuffer';
  request.send();
  if (request.status !== 200) throw new Error(`${path}: ${request.status}`);
  return request;
}

export function hasGame() {
  return ask('HEAD', '').getResponseHeader('X-Kind') === 'folder';
}

export function createFiles() {
  const written = new Map();
  const known = new Map(); // what the server said about a path
  const folders = new Map();
  const clean = (path) => path.replaceAll('\\', '/').replace(/\/+/g, '/').replace(/\/(\.\/)+/g, '/').replace(/\/\.?$/, '');
  // The path below the game's folder, or null.
  const inGame = (path) => {
    const lower = path.toLowerCase();
    return lower === GAME.toLowerCase() || lower.startsWith(`${GAME.toLowerCase()}/`) ? path.slice(GAME.length + 1) : null;
  };
  const look = (path) => {
    const name = inGame(path);
    if (name === null) return { kind: 'none' };
    const key = name.toLowerCase();
    if (!known.has(key)) {
      const reply = ask('HEAD', name);
      known.set(key, { kind: reply.getResponseHeader('X-Kind'), size: Number(reply.getResponseHeader('X-Size')), modified: BigInt(reply.getResponseHeader('X-Modified') ?? 0) });
    }
    return known.get(key);
  };

  const openFile = (given) => {
    const path = clean(given);
    const own = written.get(path.toLowerCase());
    if (!own && look(path).kind !== 'file') return null;
    const size = own ? own.length : look(path).size;
    let from = 0;
    let data = own;
    return {
      size,
      modified: own ? own.modified : look(path).modified,
      read(bytes, offset) {
        const end = Math.min(offset + bytes.length, size);
        if (offset >= end) return 0;
        if (!data || offset < from || end > from + data.length) {
          from = size <= WHOLE ? 0 : offset;
          const last = size <= WHOLE ? size : Math.min(size, Math.max(end, offset + PART));
          data = new Uint8Array(ask('GET', inGame(path), [from, last]).response);
        }
        const part = data.subarray(offset - from, end - from);
        bytes.set(part);
        return part.length;
      },
    };
  };
  return {
    openFile,
    readFile(path) {
      const file = openFile(path);
      if (!file) return null;
      const bytes = new Uint8Array(file.size);
      file.read(bytes, 0);
      return bytes;
    },
    listFolder(given) {
      const path = clean(given);
      if (look(path).kind === 'folder') {
        const key = path.toLowerCase();
        if (!folders.has(key)) folders.set(key, JSON.parse(new TextDecoder().decode(ask('GET', inGame(path)).response)));
        return folders.get(key);
      }
      const start = `${path.toLowerCase()}/`;
      const names = [...written.keys()].filter((name) => name.startsWith(start) && !name.slice(start.length).includes('/'));
      return names.length ? names.map((name) => ({ name: name.slice(start.length), folder: false })) : null;
    },
    writeFile: (path, bytes) => written.set(clean(path).toLowerCase(), Object.assign(bytes, { modified: BigInt(Date.now()) * 1000000n })),
    removeFile: (path) => written.delete(clean(path).toLowerCase()),
    makeFolder: () => true,
  };
}
