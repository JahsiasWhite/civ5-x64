// node tests/shaders.mjs <CivilizationV_DX11.exe> <interface_shaders.cpp>: the web build can translate every shader the interface uses.
import { readFileSync } from 'node:fs';
import { translateShader } from '../platform/web/shaders.js';

const program = readFileSync(process.argv[2]);
const pairs = [...readFileSync(process.argv[3], 'utf8').matchAll(/\{\{(0x\w+), .*?\}, \{(0x\w+), .*?\}\}/g)];
const header = program.readUInt32LE(0x3c);
const sections = header + 24 + program.readUInt16LE(header + 20);

// The shader at an address, for hardware of level 10.0
function read(address) {
  for (let i = 0; i < program.readUInt16LE(header + 6); ++i) {
    const section = sections + 40 * i;
    const from = address - 0x400000 - program.readUInt32LE(section + 12);
    if (from < 0 || from >= program.readUInt32LE(section + 16)) continue;
    const start = program.readUInt32LE(section + 20) + from;
    return new Uint8Array(program.subarray(start, start + program.readUInt32LE(start + 24)));
  }
  throw new Error('not in the program');
}

const stages = new Map(pairs.flatMap(([, vertex, pixel]) => [[vertex, '@vertex'], [pixel, '@fragment']]));
let failed = stages.size !== 18;
if (failed) console.log(`${stages.size} shaders listed, not 18`);
for (const [address, stage] of stages) {
  try {
    const text = translateShader(read(Number(address)));
    if (!text.includes(stage) || /undefined|NaN|\[object/.test(text)) throw new Error(`wrong text:\n${text}`);
  } catch (error) {
    console.log(`${address}: ${error.message}`);
    failed = true;
  }
}
console.log(failed ? 'FAILED' : `${stages.size} shaders translated`);
process.exitCode = failed ? 1 : 0;
