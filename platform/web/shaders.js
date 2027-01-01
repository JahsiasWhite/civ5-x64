// Turns the game's shaders (Direct3D 10.0's code, "DXBC") into WebGPU's language.
// Registers hold bits, as in Direct3D: each instruction says whether they are numbers with fractions.
const FLOAT = 3;
const POSITION = 1; // the system's value, in a signature

const LETTERS = 'xyzw';
const TEMPORARY = 0, INPUT = 1, OUTPUT = 2, IMMEDIATE = 4, SAMPLER = 6, TEXTURE = 7, CONSTANTS = 8;

// By the code's number: how many sources, and what becomes of them
const MATHS = {
  0: [2, (a, b) => `${a} + ${b}`],
  14: [2, (a, b) => `${a} / ${b}`],
  26: [1, (a) => `fract(${a})`],
  50: [3, (a, b, c) => `${a} * ${b} + ${c}`],
  51: [2, (a, b) => `min(${a}, ${b})`],
  52: [2, (a, b) => `max(${a}, ${b})`],
  56: [2, (a, b) => `${a} * ${b}`],
  64: [1, (a) => `round(${a})`],
  65: [1, (a) => `floor(${a})`],
  66: [1, (a) => `ceil(${a})`],
  67: [1, (a) => `trunc(${a})`],
};
const COMPARISONS = { 24: '==', 29: '>=', 49: '<', 57: '!=' };
const DOTS = { 15: 2, 16: 3, 17: 4 };

function readParts(bytes) {
  const view = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
  const parts = {};
  for (let i = 0; i < view.getUint32(28, true); i++) {
    const at = view.getUint32(32 + 4 * i, true);
    const name = String.fromCharCode(...bytes.subarray(at, at + 4));
    parts[name] = new DataView(bytes.buffer, bytes.byteOffset + at + 8, view.getUint32(at + 4, true));
  }
  return parts;
}

// The registers that go in or out. Values that share one are put together.
function readSignature(view) {
  const registers = new Map();
  for (let i = 0; i < view.getUint32(0, true); i++) {
    const [system, type, register] = [8, 12, 16].map((at) => view.getUint32(8 + 24 * i + at, true));
    registers.set(register, { register, type, isPosition: system === POSITION });
  }
  return [...registers.values()];
}

const vector = (type, size) => (size === 1 ? type : `vec${size}<${type}>`);

class Translator {
  constructor(code, result) {
    this.code = code;
    this.result = result;
    this.at = 2;
    this.lines = [];
    this.textures = new Set();
    this.samplers = new Set();
    this.constants = new Map(); // how many numbers each list has
    this.temporaries = 0;
  }

  next() {
    return this.code.getUint32(4 * this.at++, true);
  }

  readOperand() {
    const token = this.next();
    const operand = { type: (token >> 12) & 0xff, negative: false, absolute: false, indices: [] };
    for (let more = token >>> 31; more; ) {
      const extra = this.next();
      more = extra >>> 31;
      if ((extra & 0x3f) === 1) {
        operand.negative = !!(extra & 0x40);
        operand.absolute = !!(extra & 0x80);
      }
    }
    const components = token & 3;
    const choice = (token >> 2) & 3;
    const chosen = (token >> 4) & 0xff;
    operand.mask = components === 2 && choice === 0 ? [0, 1, 2, 3].filter((i) => chosen & (1 << i)) : [0];
    operand.swizzle = components !== 2 ? [0, 0, 0, 0] : choice === 1 ? [0, 2, 4, 6].map((i) => (chosen >> i) & 3) : Array(4).fill(chosen & 3);
    if (operand.type === IMMEDIATE) {
      operand.values = Array.from({ length: components === 2 ? 4 : 1 }, () => this.next());
      if (components === 2) operand.swizzle = [0, 1, 2, 3];
      return operand;
    }
    for (let i = 0; i < ((token >> 20) & 3); i++) {
      const kind = (token >> (22 + 3 * i)) & 7;
      if (kind !== 0 && kind !== 2 && kind !== 3) throw new Error(`shader: index ${kind}`);
      const fixed = kind === 2 ? 0 : this.next();
      operand.indices.push(kind === 0 ? fixed : `${fixed}u + ${this.bits(this.readOperand(), [0])}`);
    }
    return operand;
  }

  name({ type, indices }) {
    if (type === TEMPORARY) return `r${indices[0]}`;
    if (type === INPUT) return `v${indices[0]}`;
    if (type === OUTPUT) return `o${indices[0]}`;
    if (type === CONSTANTS) return `c${indices[0]}[${indices[1]}]`;
    throw new Error(`shader: operand ${type}`);
  }

  // What a source gives the components that are written
  bits(source, mask) {
    const at = mask.map((i) => source.swizzle[i]);
    if (source.type !== IMMEDIATE) return `${this.name(source)}.${at.map((i) => LETTERS[i]).join('')}`;
    const values = at.map((i) => `0x${source.values[i].toString(16)}u`);
    return at.length === 1 ? values[0] : `${vector('u32', at.length)}(${values.join(', ')})`;
  }

  floats(source, mask) {
    let text = `bitcast<${vector('f32', mask.length)}>(${this.bits(source, mask)})`;
    if (source.absolute) text = `abs(${text})`;
    return source.negative ? `(-${text})` : text;
  }

  write({ mask, ...target }, text) {
    const name = this.name(target);
    if (mask.length === 1) this.lines.push(`${name}.${LETTERS[mask[0]]} = ${text};`);
    else this.lines.push(`{ let t = ${text}; ${mask.map((to, i) => `${name}.${LETTERS[to]} = t.${LETTERS[i]};`).join(' ')} }`);
  }

  writeFloats(target, text, limited) {
    const type = vector('f32', target.mask.length);
    this.write(target, `bitcast<${vector('u32', target.mask.length)}>(${limited ? `clamp(${text}, ${type}(0), ${type}(1))` : `${type}(${text})`})`);
  }

  translate() {
    const end = this.code.getUint32(4, true);
    while (this.at < end) this.translateOne();
  }

  translateOne() {
    const start = this.at;
    const token = this.next();
    const code = token & 0x7ff;
    const limited = !!(token & 0x2000);
    for (let more = token >>> 31; more; ) more = this.next() >>> 31;
    const end = start + ((token >> 24) & 0x7f);
    const test = (source) => `${this.bits(source, [0])} ${token & 0x40000 ? '!=' : '=='} 0u`;

    if (MATHS[code]) {
      const [count, make] = MATHS[code];
      const target = this.readOperand();
      this.writeFloats(target, make(...Array.from({ length: count }, () => this.floats(this.readOperand(), target.mask))), limited);
    } else if (COMPARISONS[code]) {
      const target = this.readOperand();
      const size = target.mask.length;
      const [a, b] = [0, 0].map(() => this.floats(this.readOperand(), target.mask));
      this.write(target, `select(${vector('u32', size)}(0), ${vector('u32', size)}(0xffffffffu), ${a} ${COMPARISONS[code]} ${b})`);
    } else if (DOTS[code]) {
      const target = this.readOperand();
      const [a, b] = [0, 0].map(() => this.floats(this.readOperand(), [0, 1, 2, 3].slice(0, DOTS[code])));
      this.writeFloats(target, `dot(${a}, ${b})`, limited);
    } else if (code === 54) { // mov
      const target = this.readOperand();
      const source = this.readOperand();
      if (source.negative || source.absolute || limited) this.writeFloats(target, this.floats(source, target.mask), limited);
      else this.write(target, this.bits(source, target.mask));
    } else if (code === 55) { // movc
      const target = this.readOperand();
      const when = this.bits(this.readOperand(), target.mask);
      const [yes, no] = [0, 0].map(() => this.floats(this.readOperand(), target.mask));
      this.writeFloats(target, `select(${no}, ${yes}, ${when} != ${vector('u32', target.mask.length)}(0))`, limited);
    } else if (code === 86) { // utof
      const target = this.readOperand();
      this.writeFloats(target, `${vector('f32', target.mask.length)}(${this.bits(this.readOperand(), target.mask)})`, limited);
    } else if (code === 69 || code === 72) { // sample, sample_l
      const target = this.readOperand();
      const place = this.floats(this.readOperand(), [0, 1]);
      const texture = this.readOperand();
      const sampler = this.readOperand();
      const names = `t${texture.indices[0]}, s${sampler.indices[0]}, ${place}`;
      const read = code === 69 ? `textureSample(${names})` : `textureSampleLevel(${names}, ${this.floats(this.readOperand(), [0])})`;
      this.writeFloats(target, `${read}.${target.mask.map((i) => LETTERS[texture.swizzle[i]]).join('')}`, limited);
    } else if (code === 13) this.lines.push(`if (${test(this.readOperand())}) { discard; }`);
    else if (code === 31) this.lines.push(`if (${test(this.readOperand())}) {`);
    else if (code === 18) this.lines.push('} else {');
    else if (code === 21) this.lines.push('}');
    else if (code === 62) this.lines.push(`return ${this.result};`); // ret
    else if (code === 88) { // a texture: flat ones only
      if (((token >> 11) & 0x1f) !== 3) throw new Error('shader: kind of texture');
      this.textures.add(this.readOperand().indices[0]);
    } else if (code === 89) {
      const [list, size] = this.readOperand().indices;
      this.constants.set(list, size);
    } else if (code === 90) this.samplers.add(this.readOperand().indices[0]);
    else if (code === 104) this.temporaries = this.next();
    else if (!(code >= 95 && code <= 103) && code !== 106 && code !== 58) throw new Error(`shader: code ${code}`);
    this.at = end;
  }
}

export const FIRST_TEXTURE = 0;
export const FIRST_SAMPLER = 4;

// Its function is main. Group 0 has the lists of constants, by number; group 1 the textures, then the samplers.
export function translateShader(bytes) {
  const { SHDR, ISGN, OSGN } = readParts(bytes);
  if (!SHDR || SHDR.getUint32(0, true) >>> 16 > 1) throw new Error('shader: kind');
  const isPixel = SHDR.getUint32(0, true) >>> 16 === 0;
  const inputs = readSignature(ISGN);
  const outputs = readSignature(OSGN);
  const translator = new Translator(SHDR, `Output(${outputs.map(({ register }) => `bitcast<vec4<f32>>(o${register})`).join(', ')})`);
  translator.translate();
  const declare = (prefix) => ({ register, type, isPosition }) =>
    `  ${isPosition ? '@builtin(position)' : `@location(${register})`} ${prefix}${register}: vec4<${type === FLOAT ? 'f32' : 'u32'}>,`;
  return `diagnostic(off, derivative_uniformity);
${[...translator.constants].map(([list, size]) => `@group(0) @binding(${list}) var<uniform> c${list}: array<vec4<u32>, ${size}>;`).join('\n')}
${[...translator.textures].map((i) => `@group(1) @binding(${FIRST_TEXTURE + i}) var t${i}: texture_2d<f32>;`).join('\n')}
${[...translator.samplers].map((i) => `@group(1) @binding(${FIRST_SAMPLER + i}) var s${i}: sampler;`).join('\n')}
struct Input {
${inputs.map(declare('v')).join('\n')}
}
struct Output {
${outputs.map(declare('o')).join('\n')}
}
@${isPixel ? 'fragment' : 'vertex'} fn main(input: Input) -> Output {
${inputs.map(({ register, type }) => `  let v${register} = ${type === FLOAT ? `bitcast<vec4<u32>>(input.v${register})` : `input.v${register}`};`).join('\n')}
${Array.from({ length: translator.temporaries }, (_, i) => `  var r${i}: vec4<u32>;`).join('\n')}
${outputs.map(({ register }) => `  var o${register}: vec4<u32>;`).join('\n')}
${translator.lines.map((line) => `  ${line}`).join('\n')}
}
`;
}
