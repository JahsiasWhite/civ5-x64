// Runs the game off the page's thread. Takes the window's messages and size from the page.
import { readCursor } from './cursor.js';
import { createFiles, GAME, hasGame } from './files.js';
import { MOUSE_MOVE } from './messages.js';
import { createRenderer } from './renderer.js';
import { load, run } from './wasi.js';

const print = (line) => postMessage({ line });
const tell = (notice) => postMessage({ notice });
let queue = [];
let canvas;
let size;
let screenSize;
let resized = false;

onmessage = ({ data }) => {
  if (data.canvas) canvas = data.canvas;
  else if (data.size) {
    size = data.size;
    screenSize = data.screen;
    resized = true;
  } else queue.push(data);
};

async function program(name) {
  const response = await fetch(`build/${name}.wasm`);
  if (!response.ok) throw new Error(`${name}.wasm not found. Build the web preset first.`);
  return response.arrayBuffer();
}

async function start() {
  if (!hasGame()) throw new Error('This needs the installed game.');
  const files = createFiles();
  print("Building the game's databases...");
  const lines = [];
  if (await run(await program('build_databases'), (line) => lines.push(line), { args: [GAME, 'C:/databases'], ...files })) throw new Error(lines.join('\n'));
  print('Reading the main menu...');
  let game;
  const renderer = await createRenderer(canvas, () => game.memory, print, tell);
  const missing = () => {};
  const page = {
    ...(renderer ?? { addProgram: missing, addSampler: missing, addShape: missing, addTexture: missing, draw: missing }),
    captureMouse: (capture) => postMessage({ capture: !!capture }),
    setCursor: (file, length) => {
      const name = new TextDecoder().decode(new Uint8Array(game.memory.buffer, file, length));
      const bytes = name && files.readFile(`${GAME}/${name}`);
      postMessage({ cursor: bytes ? readCursor(bytes) : [] });
    },
  };
  ({ exports: game } = await load(await program('civ5'), print, { ...files, page }));
  game._initialize();
  resized = false;
  [canvas.width, canvas.height] = size;
  if (!game.openGame(...size, ...screenSize, !!renderer)) throw new Error("The main menu can't be read.");
  tell(renderer ? '' : "The game runs, but this browser can't draw it with WebGPU.");

  const frame = () => {
    if (resized) {
      game.resize(...size);
      [canvas.width, canvas.height] = size;
    }
    resized = false;
    const messages = queue;
    queue = [];
    // f_00469f70: a move of the mouse with another one right after it is skipped.
    messages.forEach(({ message, wide, extra }, i) => {
      if (message !== MOUSE_MOVE || messages[i + 1]?.message !== MOUSE_MOVE) game.handleMessage(message, wide, extra);
    });
    if (!game.update(performance.now())) return tell('The game is over.');
    if (renderer) game.draw();
    requestAnimationFrame(frame);
  };
  requestAnimationFrame(frame);
}

start().catch((error) => print(String(error)));
