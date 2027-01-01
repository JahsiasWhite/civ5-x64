// node run.mjs <program.wasm> [args]: runs it with the same loader the page uses.
import { closeSync, fstatSync, mkdirSync, openSync, readdirSync, readFileSync, readSync, unlinkSync, writeFileSync } from 'node:fs';
import { run } from './wasi.js';

const [program, ...args] = process.argv.slice(2);
const readFile = (path) => {
  try {
    return readFileSync(path);
  } catch {
    return null;
  }
};
const openFile = (path) => {
  try {
    const fd = openSync(path);
    const info = fstatSync(fd, { bigint: true });
    if (info.isFile()) return { size: Number(info.size), modified: info.mtimeNs, read: (bytes, offset) => readSync(fd, bytes, 0, bytes.length, offset), close: () => closeSync(fd) };
    closeSync(fd);
  } catch {}
  return null;
};
const listFolder = (path) => {
  try {
    return readdirSync(path, { withFileTypes: true }).map((entry) => ({ name: entry.name, folder: entry.isDirectory() }));
  } catch {
    return null;
  }
};
const removeFile = (path) => {
  try {
    unlinkSync(path);
    return true;
  } catch {
    return false;
  }
};
const makeFolder = (path) => {
  try {
    mkdirSync(path);
    return true;
  } catch {
    return false;
  }
};
const options = { args, readFile, listFolder, openFile, writeFile: writeFileSync, removeFile, makeFolder };
process.exitCode = await run(readFileSync(program), console.log, options);
