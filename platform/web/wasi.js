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
const OPEN_DIRECTORY = 2;

class Exit extends Error {
  constructor(code) {
    super(`exit ${code}`);
    this.code = code;
  }
}

// Runs a WASM program to the end and returns its exit code.
export async function run(bytes, print, options) {
  const { exports, finish } = await load(bytes, print, options);
  return finish(() => exports._start());
}

// Loads a WASM program. finish(work) does the work and returns the program's exit code. print() gets one line at a time.
// args are the program's arguments. readFile(path) returns a file's bytes, or null if there is none.
// listFolder(path) returns its entries as { name, folder }, or null. writeFile(path, bytes) saves a file
// openFile(path), if given, returns { size, modified (ns since 1970), read(bytes, offset), close() } or null, so big files aren't read whole.
// removeFile(path) deletes one and makeFolder(path) makes a folder; without them, files can only be read.
// page has the functions that the program calls on the page.
export async function load(bytes, print, { args = [], readFile = () => null, listFolder = () => null, openFile, writeFile, removeFile, makeFolder, page = {} } = {}) {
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

  // After chdir, the C library puts the folder in front of paths with a drive, too.
  const text = (ptr, size) => new TextDecoder().decode(new Uint8Array(memory.buffer, ptr, size)).replace(/^.*\/(?=[A-Za-z]:\/)/, '');
  const find = (ptr, size) => {
    const path = text(ptr, size);
    if (!cached.has(path)) cached.set(path, readFile(path));
    return cached.get(path);
  };
  // An open file, whole or in pieces.
  const open = (path) => {
    if (openFile && !cached.has(path)) return openFile(path);
    if (!cached.has(path)) cached.set(path, readFile(path));
    const data = cached.get(path);
    return data && {
      size: data.length,
      modified: data.modified,
      read(bytes, offset) {
        const part = data.subarray(offset, offset + bytes.length);
        bytes.set(part);
        return part.length;
      },
    };
  };
  const writeStat = (out, type, size, modified = 0n) => {
    new Uint8Array(memory.buffer, out, 64).fill(0);
    view().setUint8(out + 16, type);
    view().setBigUint64(out + 32, BigInt(size), true);
    view().setBigUint64(out + 48, modified, true);
    return OK;
  };

  const add = (file) => {
    let fd = ROOT + 1;
    while (files.has(fd)) fd++;
    files.set(fd, file);
    return fd;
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
      const file = files.get(fd);
      if (fd !== 1 && fd !== 2 && !file?.path) return EBADF;
      let total = 0;
      for (let i = 0; i < count; i++) {
        const ptr = view().getUint32(iovs + i * 8, true);
        const size = view().getUint32(iovs + i * 8 + 4, true);
        if (file) file.parts.push(new Uint8Array(memory.buffer, ptr, size).slice());
        else line += decoder.decode(new Uint8Array(memory.buffer, ptr, size), { stream: true });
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
      view().setUint8(out, fd < ROOT ? CHARACTER_DEVICE : fd === ROOT || files.get(fd).entries ? DIRECTORY : REGULAR_FILE);
      view().setBigUint64(out + 8, ~0n, true); // rights
      view().setBigUint64(out + 16, ~0n, true);
      return OK;
    },
    fd_filestat_get(fd, out) {
      const file = files.get(fd);
      if (!file) return EBADF;
      return writeStat(out, file.entries ? DIRECTORY : REGULAR_FILE, file.source?.size ?? 0, file.source?.modified);
    },
    path_filestat_get(fd, flags, ptr, size, out) {
      const source = open(text(ptr, size));
      if (source) {
        source.close?.();
        return writeStat(out, REGULAR_FILE, source.size, source.modified);
      }
      return listFolder(text(ptr, size)) ? writeStat(out, DIRECTORY, 0) : ENOENT;
    },
    path_open(dir, dirflags, ptr, size, oflags, rights, inheriting, fdflags, out) {
      if (oflags & CREATE_OR_TRUNCATE) {
        if (!writeFile) return EROFS;
        view().setUint32(out, add({ path: text(ptr, size), parts: [] }), true);
        return OK;
      }
      if (oflags & OPEN_DIRECTORY) {
        const entries = listFolder(text(ptr, size));
        if (!entries) return ENOENT;
        view().setUint32(out, add({ entries }), true);
        return OK;
      }
      const source = open(text(ptr, size));
      if (!source) return ENOENT;
      view().setUint32(out, add({ source, offset: 0 }), true);
      return OK;
    },
    path_unlink_file(dir, ptr, size) {
      if (!removeFile) return EROFS;
      const path = text(ptr, size);
      cached.delete(path);
      return removeFile(path) ? OK : ENOENT;
    },
    path_create_directory(dir, ptr, size) {
      if (!makeFolder) return EROFS;
      return makeFolder(text(ptr, size)) ? OK : ENOENT;
    },
    path_rename(dir, ptr, size, newDir, newPtr, newSize) {
      if (!writeFile || !removeFile) return EROFS;
      const [from, to, data] = [text(ptr, size), text(newPtr, newSize), find(ptr, size)];
      if (!data) return ENOENT;
      writeFile(to, data);
      cached.set(to, data);
      cached.delete(from);
      return removeFile(from) ? OK : ENOENT;
    },
    // Each entry is a 24-byte header and a name; the last one is cut off when the buffer is full.
    fd_readdir(fd, ptr, size, cookie, out) {
      const entries = files.get(fd)?.entries;
      if (!entries) return EBADF;
      let used = 0;
      for (let i = Number(cookie); i < entries.length && used < size; i++) {
        const name = new TextEncoder().encode(entries[i].name);
        const entry = new Uint8Array(24 + name.length);
        const header = new DataView(entry.buffer);
        header.setBigUint64(0, BigInt(i + 1), true); // where the next one starts
        header.setBigUint64(8, BigInt(i + 1), true); // a number for the file
        header.setUint32(16, name.length, true);
        header.setUint8(20, entries[i].folder ? DIRECTORY : REGULAR_FILE);
        entry.set(name, 24);
        const part = entry.subarray(0, size - used);
        new Uint8Array(memory.buffer, ptr + used, part.length).set(part);
        used += part.length;
      }
      view().setUint32(out, used, true);
      return OK;
    },
    fd_read(fd, iovs, count, out) {
      const file = files.get(fd);
      if (!file?.source) return EBADF;
      let total = 0;
      for (let i = 0; i < count; i++) {
        const ptr = view().getUint32(iovs + i * 8, true);
        const size = view().getUint32(iovs + i * 8 + 4, true);
        const done = file.source.read(new Uint8Array(memory.buffer, ptr, size), file.offset);
        file.offset += done;
        total += done;
      }
      view().setUint32(out, total, true);
      return OK;
    },
    fd_seek(fd, offset, whence, out) {
      const file = files.get(fd);
      if (file?.parts) {
        // A file being written only grows, so its end is the one place to be.
        const end = file.parts.reduce((sum, part) => sum + part.length, 0);
        if ([0, end, end][whence] + Number(offset) !== end) return EINVAL;
        view().setBigUint64(out, BigInt(end), true);
        return OK;
      }
      if (!file?.source) return EBADF;
      const target = [0, file.offset, file.source.size][whence] + Number(offset);
      if (target < 0) return EINVAL;
      file.offset = target;
      view().setBigUint64(out, BigInt(target), true);
      return OK;
    },
    fd_close(fd) {
      const file = files.get(fd);
      if (!file) return EBADF;
      files.delete(fd);
      file.source?.close?.();
      if (!file.path) return OK;
      const data = Object.assign(new Uint8Array(file.parts.reduce((sum, part) => sum + part.length, 0)), { modified: BigInt(Date.now()) * 1000000n });
      file.parts.reduce((at, part) => (data.set(part, at), at + part.length), 0);
      cached.set(file.path, data);
      writeFile(file.path, data);
      return OK;
    },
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
    if (from === 'page' && page[name]) continue;
    if (from !== 'wasi_snapshot_preview1') throw new Error(`Unknown import ${from}.${name}`);
    // Every other fd_ and path_ call is refused.
    wasi[name] = calls[name] ?? (/^(fd|path)_/.test(name) ? () => EBADF : () => ENOSYS);
  }
  const instance = await WebAssembly.instantiate(module, { wasi_snapshot_preview1: wasi, page });
  memory = instance.exports.memory;

  const finish = (work) => {
    let code = 0;
    try {
      work();
    } catch (error) {
      if (!(error instanceof Exit)) throw error;
      code = error.code;
    }
    if (line) print(line);
    return code;
  };
  return { exports: instance.exports, finish };
}
