// Runs one WASM program off the page's thread, so the page stays usable.
import { run } from './wasi.js';

onmessage = async ({ data: program }) => {
  try {
    const response = await fetch(program);
    if (!response.ok) throw new Error(`${program} not found. Build the web preset first.`);
    const code = await run(await response.arrayBuffer(), (line) => postMessage({ line }));
    postMessage({ code });
  } catch (error) {
    postMessage({ line: String(error) });
    postMessage({ code: 1 });
  }
};
