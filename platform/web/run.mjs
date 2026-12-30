// node run.mjs <program.wasm>: runs it with the same loader the page uses.
import { readFile } from 'node:fs/promises';
import { run } from './wasi.js';

process.exitCode = await run(await readFile(process.argv[2]), console.log);
