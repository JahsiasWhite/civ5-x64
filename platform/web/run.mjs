// node run.mjs <program.wasm> [args]: runs it with the same loader the page uses.
import { readdirSync, readFileSync, writeFileSync } from 'node:fs';
import { run } from './wasi.js';

const [program, ...args] = process.argv.slice(2);
const readFile = (path) => {
  try {
    return readFileSync(path);
  } catch {
    return null;
  }
};
const listFolder = (path) => {
  try {
    return readdirSync(path, { withFileTypes: true }).map((entry) => ({ name: entry.name, folder: entry.isDirectory() }));
  } catch {
    return null;
  }
};
const options = { args, readFile, listFolder, writeFile: writeFileSync };
process.exitCode = await run(readFileSync(program), console.log, options);
