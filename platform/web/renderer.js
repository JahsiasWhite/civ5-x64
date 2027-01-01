// The page's side of renderer.cpp: WebGPU.
import { FIRST_SAMPLER, FIRST_TEXTURE, translateShader } from './shaders.js';

const TEXTURES = 4; // for one thing to draw
const CONSTANTS = 512; // the most that one thing has, rounded up
const CAMERA = 256;
const ENTRY = 17; // numbers in an entry

const VERTEX_FORMATS = { 6: 'float32x3', 16: 'float32x2', 28: 'unorm8x4', 30: 'uint8x4' };

// DXGI's formats. `convert` is for those that WebGPU lacks or can't smooth.
const copyEach = (Type, make) => (bytes) => make(new Type(bytes.slice().buffer));
const toFloats = copyEach(Uint16Array, (from) => Float32Array.from(from, (value) => value / 0xffff));
const toAlpha = copyEach(Uint8Array, (from) => Uint8Array.from({ length: from.length * 4 }, (_, i) => (i % 4 === 3 ? from[i >> 2] : 0)));
const FORMATS = {
  2: { name: 'rgba32float' },
  10: { name: 'rgba16float' },
  11: { name: 'rgba32float', convert: toFloats },
  28: { name: 'rgba8unorm' },
  34: { name: 'rg16float' },
  41: { name: 'r32float' },
  54: { name: 'r16float' },
  56: { name: 'r32float', convert: toFloats },
  61: { name: 'r8unorm' },
  65: { name: 'rgba8unorm', convert: toAlpha },
  71: { name: 'bc1-rgba-unorm', block: 4 },
  74: { name: 'bc2-rgba-unorm', block: 4 },
  77: { name: 'bc3-rgba-unorm', block: 4 },
};

// Null if the browser can't. getMemory gives the program's memory; print logs, tell shows the player.
export async function createRenderer(canvas, getMemory, print, tell) {
  const adapter = await navigator.gpu?.requestAdapter();
  const needed = ['texture-compression-bc', 'float32-filterable'];
  if (!needed.every((name) => adapter?.features.has(name))) return null;
  const { maxTextureDimension2D } = adapter.limits;
  const device = await adapter.requestDevice({ requiredFeatures: needed, requiredLimits: { maxTextureDimension2D } });
  const told = new Set();
  device.onuncapturederror = ({ error }) => {
    if (!told.has(error.message)) print(`WebGPU: ${error.message}`);
    told.add(error.message);
  };
  device.lost.then(() => tell('The graphics hardware stopped working.'));
  const context = canvas.getContext('webgpu');
  const format = navigator.gpu.getPreferredCanvasFormat();
  context.configure({ device, format, alphaMode: 'opaque' });

  const both = GPUShaderStage.VERTEX | GPUShaderStage.FRAGMENT;
  const constantsLayout = device.createBindGroupLayout({ entries: [0, 1].map((binding) => ({ binding, visibility: both, buffer: { hasDynamicOffset: true } })) });
  const each = (first, make) => Array.from({ length: TEXTURES }, (_, i) => ({ binding: first + i, visibility: GPUShaderStage.FRAGMENT, ...make }));
  const texturesLayout = device.createBindGroupLayout({ entries: [...each(FIRST_TEXTURE, { texture: {} }), ...each(FIRST_SAMPLER, { sampler: {} })] });
  const layout = device.createPipelineLayout({ bindGroupLayouts: [constantsLayout, texturesLayout] });

  const programs = new Map();
  const samplers = [];
  const shapes = [];
  const textures = new Map();
  const groups = new Map(); // of textures and samplers, by their numbers
  const nothing = device.createTexture({ size: [1, 1], format: 'rgba8unorm', usage: GPUTextureUsage.TEXTURE_BINDING }).createView();
  const bytes = (start, size) => new Uint8Array(getMemory().buffer, start, size);
  const numbers = (start, count) => new Uint32Array(getMemory().buffer, start, count);

  const makeBuffer = (usage, start, size) => {
    const buffer = device.createBuffer({ size, usage: usage | GPUBufferUsage.COPY_DST });
    device.queue.writeBuffer(buffer, 0, getMemory().buffer, start, size);
    return buffer;
  };
  // What changes each frame; it grows as it is needed.
  const growing = (usage) => {
    let buffer = null;
    return (start, size, room) => {
      const isNew = !buffer || buffer.size < room;
      if (isNew) {
        buffer?.destroy();
        buffer = device.createBuffer({ size: Math.max(room, 1 << 16) * 2, usage: usage | GPUBufferUsage.COPY_DST });
      }
      if (size) device.queue.writeBuffer(buffer, 0, getMemory().buffer, start, size);
      return { buffer, isNew };
    };
  };
  const fillConstants = growing(GPUBufferUsage.UNIFORM);
  const fillLines = growing(GPUBufferUsage.VERTEX);
  let constantsGroup;

  const getGroup = (entry) => {
    const count = entry[8];
    const key = Array.from(entry.subarray(8, ENTRY)).join();
    if (!groups.has(key)) {
      const entries = Array.from({ length: TEXTURES }, (_, i) => [
        { binding: FIRST_TEXTURE + i, resource: (i < count && textures.get(entry[9 + i])) || nothing },
        { binding: FIRST_SAMPLER + i, resource: samplers[i < count ? entry[13 + i] : 0] },
      ]).flat();
      groups.set(key, device.createBindGroup({ layout: texturesLayout, entries }));
    }
    return groups.get(key);
  };

  return {
    addProgram(program, flags, vertex, vertexSize, pixel, pixelSize, parts, partCount, stride) {
      const compile = (start, size) => ({ module: device.createShaderModule({ code: translateShader(bytes(start, size)) }) });
      // Each part: its name, number, format and place
      const attributes = Array.from({ length: partCount }, (_, i) => {
        const [, , dxgi, offset] = numbers(parts + 16 * i, 4);
        return { shaderLocation: i, format: VERTEX_FORMATS[dxgi], offset };
      });
      // Number 8 of f_008244d0
      const blend = {
        color: { srcFactor: 'src-alpha', dstFactor: 'one-minus-src-alpha', operation: 'add' },
        alpha: { srcFactor: 'one', dstFactor: 'one', operation: 'add' },
      };
      programs.set(`${program},${flags}`, device.createRenderPipeline({
        layout,
        vertex: { ...compile(vertex, vertexSize), buffers: [{ arrayStride: stride, attributes }] },
        fragment: { ...compile(pixel, pixelSize), targets: [{ format, blend }] },
      }));
    },
    // With Direct3D's numbers. Number 12 compares, which the interface doesn't use.
    addSampler(number, filter, address) {
      const near = (bit) => (filter & bit ? 'linear' : 'nearest');
      const mode = address === 1 ? 'repeat' : 'clamp-to-edge';
      samplers[number] = device.createSampler({ minFilter: near(0x10), magFilter: near(4), mipmapFilter: near(1), addressModeU: mode, addressModeV: mode });
    },
    addShape(number, vertices, verticesSize, indices, indicesSize) {
      shapes[number] = { vertices: makeBuffer(GPUBufferUsage.VERTEX, vertices, verticesSize), indices: makeBuffer(GPUBufferUsage.INDEX, indices, indicesSize) };
    },
    addTexture(record, dxgi, width, height, levels, levelCount, data, size) {
      const known = FORMATS[dxgi];
      if (!known) return print(`WebGPU: no texture format ${dxgi}`);
      const block = known.block ?? 1;
      const texture = device.createTexture({
        size: [width, height],
        mipLevelCount: levelCount,
        format: known.name,
        usage: GPUTextureUsage.TEXTURE_BINDING | GPUTextureUsage.COPY_DST,
      });
      for (let mipLevel = 0; mipLevel < levelCount; mipLevel++) {
        const [levelWidth, levelHeight, pitch, offset] = numbers(levels + 16 * mipLevel, 4);
        const rows = Math.ceil(levelHeight / block);
        const part = bytes(data + offset, Math.min(pitch * rows, size - offset));
        const converted = known.convert ? known.convert(part) : part;
        device.queue.writeTexture({ texture, mipLevel }, converted, { bytesPerRow: (pitch * converted.byteLength) / part.byteLength, rowsPerImage: rows },
          [Math.ceil(levelWidth / block) * block, rows * block]);
      }
      textures.set(record, texture.createView());
      groups.clear();
    },
    draw(constants, constantsSize, lines, linesSize, entries, entryCount) {
      const { buffer, isNew } = fillConstants(constants, constantsSize, constantsSize + CONSTANTS);
      if (isNew) {
        constantsGroup = device.createBindGroup({
          layout: constantsLayout,
          entries: [CONSTANTS, CAMERA].map((size, binding) => ({ binding, resource: { buffer, size } })),
        });
      }
      const lineVertices = fillLines(lines, linesSize, linesSize).buffer;
      const commands = device.createCommandEncoder();
      const pass = commands.beginRenderPass({
        colorAttachments: [{ view: context.getCurrentTexture().createView(), loadOp: 'clear', clearValue: [0.2, 0.2, 0.2, 1], storeOp: 'store' }], // 0067d1f0
      });
      for (let i = 0; i < entryCount; i++) {
        const entry = new Int32Array(getMemory().buffer, entries + 4 * ENTRY * i, ENTRY);
        const [program, flags, start, camera, vertices, indices, line, count] = entry;
        pass.setPipeline(programs.get(`${program},${flags}`));
        pass.setBindGroup(0, constantsGroup, [start, camera]);
        pass.setBindGroup(1, getGroup(entry));
        if (line < 0) pass.setVertexBuffer(0, shapes[vertices].vertices);
        else pass.setVertexBuffer(0, lineVertices, line);
        pass.setIndexBuffer(shapes[indices].indices, 'uint32');
        pass.drawIndexed(count);
      }
      pass.end();
      device.queue.submit([commands.finish()]);
    },
  };
}
