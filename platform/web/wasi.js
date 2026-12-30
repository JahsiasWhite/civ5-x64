// The few WASI calls the WASM build needs, for browsers and Node.
const OK = 0;
const EBADF = 8;
const EINVAL = 28;
const ENOENT = 44;
const ENOSYS = 52;
const EROFS = 69;

const CHARACTER_DEVICE = 2;
const DIRECTORY = 3;
const REGULAR_FILE = 4;
const ROOT = 3; // the one folder, where every path starts
const CREATE_OR_TRUNCATE = 1 | 8;

class Exit extends Error {
  constructor(code) {
    super(`exit ${code}`);
    this.code = code;
  }
}

// Runs a WASM program to the end and returns its exit code. print() gets one line at a time.
// args are the program's arguments. readFile(path) returns a file's bytes, or null if there is none;
// files can only be read.
export async function run(bytes, print, { args = [], readFile = () => null } = {}) {
  let memory;
  let line = '';
  const decoder = new TextDecoder();
  const encode = (strings) => strings.map((string) => new TextEncoder().encode(`${string}\0`));
  const argv = encode(['program', ...args]);
  // The user's language, which ICU uses when it doesn't know the one it's asked for.
  const environment = encode([`LANG=${Intl.DateTimeFormat().resolvedOptions().locale.replaceAll('-', '_')}`]);
  const files = new Map(); // open files, by number
  const cached = new Map();
  const view = () => new DataView(memory.buffer);

  const find = (ptr, size) => {
    const path = new TextDecoder().decode(new Uint8Array(memory.buffer, ptr, size));
    if (!cached.has(path)) cached.set(path, readFile(path));
    return cached.get(path);
  };
  const writeStat = (out, type, size) => {
    new Uint8Array(memory.buffer, out, 64).fill(0);
    view().setUint8(out + 16, type);
    view().setBigUint64(out + 32, BigInt(size), true);
    return OK;
  };

  const writeSizes = (strings, count, size) => {
    view().setUint32(count, strings.length, true);
    view().setUint32(size, strings.reduce((sum, string) => sum + string.length, 0), true);
    return OK;
  };
  const writeStrings = (strings, pointers, text) => {
    strings.forEach((string, i) => {
      view().setUint32(pointers + i * 4, text, true);
      new Uint8Array(memory.buffer, text, string.length).set(string);
      text += string.length;
    });
    return OK;
  };

  const calls = {
    args_sizes_get: (count, size) => writeSizes(argv, count, size),
    args_get: (pointers, text) => writeStrings(argv, pointers, text),
    environ_sizes_get: (count, size) => writeSizes(environment, count, size),
    environ_get: (pointers, text) => writeStrings(environment, pointers, text),
    clock_time_get(id, precision, out) {
      const ms = id === 0 ? Date.now() : performance.now();
      view().setBigUint64(out, BigInt(Math.round(ms * 1e6)), true);
      return OK;
    },
    random_get(ptr, size) {
      crypto.getRandomValues(new Uint8Array(memory.buffer, ptr, size));
      return OK;
    },
    fd_write(fd, iovs, count, written) {
      if (fd !== 1 && fd !== 2) return EBADF;
      let total = 0;
      for (let i = 0; i < count; i++) {
        const ptr = view().getUint32(iovs + i * 8, true);
        const size = view().getUint32(iovs + i * 8 + 4, true);
        line += decoder.decode(new Uint8Array(memory.buffer, ptr, size), { stream: true });
        total += size;
      }
      const lines = line.split('\n');
      line = lines.pop();
      lines.forEach((text) => print(text));
      view().setUint32(written, total, true);
      return OK;
    },
    fd_prestat_get(fd, out) {
      if (fd !== ROOT) return EBADF;
      view().setUint32(out, 0, true);
      view().setUint32(out + 4, 1, true);
      return OK;
    },
    fd_prestat_dir_name(fd, ptr) {
      if (fd !== ROOT) return EBADF;
      view().setUint8(ptr, '.'.charCodeAt(0));
      return OK;
    },
    fd_fdstat_get(fd, out) {
      if (fd > ROOT && !files.has(fd)) return EBADF;
      new Uint8Array(memory.buffer, out, 24).fill(0);
      view().setUint8(out, fd < ROOT ? CHARACTER_DEVICE : fd === ROOT ? DIRECTORY : REGULAR_FILE);
      view().setBigUint64(out + 8, ~0n, true); // rights
      view().setBigUint64(out + 16, ~0n, true);
      return OK;
    },
    fd_filestat_get(fd, out) {
      const file = files.get(fd);
      return file ? writeStat(out, REGULAR_FILE, file.data.length) : EBADF;
    },
    path_filestat_get(fd, flags, ptr, size, out) {
      const data = find(ptr, size);
      return data ? writeStat(out, REGULAR_FILE, data.length) : ENOENT;
    },
    path_open(dir, dirflags, ptr, size, oflags, rights, inheriting, fdflags, out) {
      if (oflags & CREATE_OR_TRUNCATE) return EROFS;
      const data = find(ptr, size);
      if (!data) return ENOENT;
      let fd = ROOT + 1;
      while (files.has(fd)) fd++;
      files.set(fd, { data, offset: 0 });
      view().setUint32(out, fd, true);
      return OK;
    },
    fd_read(fd, iovs, count, out) {
      const file = files.get(fd);
      if (!file) return EBADF;
      let total = 0;
      for (let i = 0; i < count; i++) {
        const ptr = view().getUint32(iovs + i * 8, true);
        const size = view().getUint32(iovs + i * 8 + 4, true);
        const part = file.data.subarray(file.offset, file.offset + size);
        new Uint8Array(memory.buffer, ptr, size).set(part);
        file.offset += part.length;
        total += part.length;
      }
      view().setUint32(out, total, true);
      return OK;
    },
    fd_seek(fd, offset, whence, out) {
      const file = files.get(fd);
      if (!file) return EBADF;
      const target = [0, file.offset, file.data.length][whence] + Number(offset);
      if (target < 0) return EINVAL;
      file.offset = target;
      view().setBigUint64(out, BigInt(target), true);
      return OK;
    },
    fd_close: (fd) => (files.delete(fd) ? OK : EBADF),
    // Timers only. There is one thread, so a sleep has to spin.
    poll_oneoff(subs, events, count, out) {
      const CLOCK = 0;
      const ABSOLUTE = 1;
      if (count !== 1 || view().getUint8(subs + 8) !== CLOCK) return ENOSYS;
      const id = view().getUint32(subs + 16, true);
      const timeout = Number(view().getBigUint64(subs + 24, true)) / 1e6;
      const now = () => (id === 0 ? Date.now() : performance.now());
      const absolute = view().getUint16(subs + 40, true) & ABSOLUTE;
      const end = absolute ? timeout : now() + timeout;
      while (now() < end);
      new Uint8Array(memory.buffer, events, 32).fill(0);
      view().setBigUint64(events, view().getBigUint64(subs, true), true);
      view().setUint32(out, 1, true);
      return OK;
    },
    proc_exit(code) {
      throw new Exit(code);
    },
  };

  const module = await WebAssembly.compile(bytes);
  const wasi = {};
  for (const { module: from, name } of WebAssembly.Module.imports(module)) {
    if (from !== 'wasi_snapshot_preview1') throw new Error(`Unknown import ${from}.${name}`);
    // Every other fd_ and path_ call is refused.
    wasi[name] = calls[name] ?? (/^(fd|path)_/.test(name) ? () => EBADF : () => ENOSYS);
  }
  const instance = await WebAssembly.instantiate(module, { wasi_snapshot_preview1: wasi });
  memory = instance.exports.memory;

  let code = 0;
  try {
    instance.exports._start();
  } catch (error) {
    if (!(error instanceof Exit)) throw error;
    code = error.code;
  }
  if (line) print(line);
  return code;
}
