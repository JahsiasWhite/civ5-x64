// Runs one WASM program off the page's thread, so the page stays usable.
import { run } from './wasi.js';

// The program can't wait for a promise, so its files are fetched synchronously.
function readFile(path) {
  const request = new XMLHttpRequest();
  request.open('GET', path.split('/').map(encodeURIComponent).join('/'), false);
  request.responseType = 'arraybuffer';
  request.send();
  return request.status === 200 ? new Uint8Array(request.response) : null;
}

onmessage = async ({ data: { program, args } }) => {
  try {
    const response = await fetch(program);
    if (!response.ok) throw new Error(`${program} not found. Build the web preset first.`);
    const code = await run(await response.arrayBuffer(), (line) => postMessage({ line }), { args, readFile });
    postMessage({ code });
  } catch (error) {
    postMessage({ line: String(error) });
    postMessage({ code: 1 });
  }
};
