// Runs WASM programs one after another, off the page's thread. They share the files they write.
import { createFiles, hasGame } from './files.js';
import { run } from './wasi.js';

onmessage = async ({ data: steps }) => {
  const files = createFiles();
  let stopped;
  for (const { name, args, needsGame } of steps) {
    if (!stopped && needsGame && !hasGame()) stopped = 'needs the installed game';
    if (stopped) {
      postMessage({ name, state: stopped });
      continue;
    }
    postMessage({ name, state: 'running' });
    const start = performance.now();
    let code = 1;
    try {
      const response = await fetch(`build/${name}.wasm`);
      if (!response.ok) throw new Error(`${name}.wasm not found. Build the web preset first.`);
      code = await run(await response.arrayBuffer(), (line) => postMessage({ name, line }), { args, ...files });
    } catch (error) {
      postMessage({ name, line: String(error) });
    }
    const seconds = ((performance.now() - start) / 1000).toFixed(1);
    postMessage({ name, state: `${code === 0 ? 'passed' : 'failed'} (${seconds} s)` });
    if (code !== 0) stopped = 'not run';
  }
  postMessage({ done: true });
};
