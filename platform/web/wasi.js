// The few WASI calls the WASM build needs, for browsers and Node.
const OK = 0;
const EBADF = 8;
const ENOSYS = 52;

class Exit extends Error {
  constructor(code) {
    super(`exit ${code}`);
    this.code = code;
  }
}

// Runs a WASM program to the end and returns its exit code. print() gets one line at a time.
export async function run(bytes, print) {
  let memory;
  let line = '';
  const decoder = new TextDecoder();
  const view = () => new DataView(memory.buffer);

  const calls = {
    args_sizes_get(count, size) {
      view().setUint32(count, 0, true);
      view().setUint32(size, 0, true);
      return OK;
    },
    args_get: () => OK,
    environ_sizes_get(count, size) {
      view().setUint32(count, 0, true);
      view().setUint32(size, 0, true);
      return OK;
    },
    environ_get: () => OK,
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
    // Timers only. The page has one thread, so a sleep has to spin.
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
    // No real files: every other fd_ and path_ call is refused.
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
