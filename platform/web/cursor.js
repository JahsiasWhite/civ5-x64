// The mouse's pictures: Windows' animated cursors (*.ani), a RIFF file with a .cur file for each picture.
const TICKS = 60; // a second

// Gives the steps: each with its .cur file, where the mouse points in it, and how long it shows in milliseconds.
export function readCursor(bytes) {
  const view = new DataView(bytes.buffer, bytes.byteOffset, bytes.length);
  const name = (at) => String.fromCharCode(...bytes.subarray(at, at + 4));
  const numbers = (at, size) => Array.from({ length: size >> 2 }, (_, i) => view.getUint32(at + i * 4, true));
  const pictures = [];
  let header, rates, order;
  const read = (start, end) => {
    for (let at = start; at + 8 <= end; ) {
      const size = view.getUint32(at + 4, true);
      const data = at + 8;
      const kind = name(at);
      if (kind === 'RIFF' || kind === 'LIST') read(data + 4, Math.min(end, data + size));
      else if (kind === 'anih') header = numbers(data, size);
      else if (kind === 'rate') rates = numbers(data, size);
      else if (kind === 'seq ') order = numbers(data, size);
      else if (kind === 'icon') pictures.push({ file: bytes.slice(data, data + size), x: view.getUint16(data + 10, true), y: view.getUint16(data + 12, true) });
      at = data + size + (size & 1);
    }
  };
  read(0, bytes.length);
  if (!header) return [];
  const [, , steps, , , , , rate] = header;
  return Array.from({ length: steps }, (_, i) => ({ ...pictures[order ? order[i] : i], time: ((rates ? rates[i] : rate) * 1000) / TICKS }));
}

// Gives a function that shows the steps over an element, or nothing if there are none.
export function createCursor(element) {
  let timer;
  let links = [];
  return (steps) => {
    clearTimeout(timer);
    links.forEach((link) => URL.revokeObjectURL(link));
    links = steps.map(({ file }) => URL.createObjectURL(new Blob([file], { type: 'image/x-icon' })));
    const show = (i) => {
      const { x, y, time } = steps[i];
      element.style.cursor = `url(${links[i]}) ${x} ${y}, default`;
      if (steps.length > 1) timer = setTimeout(show, time, (i + 1) % steps.length);
    };
    if (steps.length) show(0);
    else element.style.cursor = 'none';
  };
}
