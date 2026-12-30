// node run.mjs <program.wasm> [args]: runs it with the same loader the page uses.
import { readFileSync } from 'node:fs';
import { run } from './wasi.js';

const [program, ...args] = process.argv.slice(2);
const readFile = (path) => {
  try {
    return readFileSync(path);
  } catch {
    return null;
  }
};
process.exitCode = await run(readFileSync(program), console.log, { args, readFile });
