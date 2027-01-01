// Turns the browser's events into the messages Windows sends a window: { message, wide, extra }.
const SET_FOCUS = 0x07;
const KILL_FOCUS = 0x08;
const ACTIVATE_APP = 0x1c;
const KEY_DOWN = 0x100;
const KEY_UP = 0x101;
const CHARACTER = 0x102;
const SYSTEM = 4; // added to those three while Alt is held
export const MOUSE_MOVE = 0x200;
const WHEEL = 0x20a;
const WHEEL_SIDEWAYS = 0x20e;
// By the browser's number of the button: pressed; then come let go and pressed twice.
const BUTTONS = [0x201, 0x207, 0x204, 0x20b, 0x20b];
const F10 = 121;

const pair = (low, high) => (low & 0xffff) | (high << 16);

function heldKeys({ buttons, shiftKey, ctrlKey }) {
  const bit = (on, value) => (on ? value : 0);
  return bit(buttons & 1, 1) | bit(buttons & 2, 2) | bit(shiftKey, 4) | bit(ctrlKey, 8) | bit(buttons & 4, 0x10) | bit(buttons & 8, 0x20) | bit(buttons & 16, 0x40);
}

function mouse(event) {
  const place = pair(event.offsetX, event.offsetY);
  if (event.type === 'mousemove') return [{ message: MOUSE_MOVE, wide: heldKeys(event), extra: place }];
  if (event.type === 'wheel') {
    // Browsers keep Windows' 120 a notch here, and the place is the screen's.
    const at = pair(event.screenX, event.screenY);
    const turns = [[WHEEL, Math.round(event.wheelDeltaY)], [WHEEL_SIDEWAYS, -Math.round(event.wheelDeltaX)]];
    return turns.filter(([, turn]) => turn).map(([message, turn]) => ({ message, wide: pair(heldKeys(event), turn), extra: at }));
  }
  const again = event.type === 'mouseup' ? 1 : event.detail % 2 === 0 && event.detail > 0 ? 2 : 0;
  const which = event.button > 2 ? event.button - 2 : 0; // the two at the side
  return [{ message: BUTTONS[event.button] + again, wide: pair(heldKeys(event), which), extra: place }];
}

// The scan code isn't known here, so it is 0.
function keyboard(event) {
  const up = event.type === 'keyup';
  const key = event.keyCode; // Windows' number, but for a few of Firefox's
  const system = key === F10 || (event.altKey && !event.ctrlKey) || event.key === 'Alt' ? SYSTEM : 0;
  const extra = 1 | (event.altKey ? 1 << 29 : 0) | (event.repeat || up ? 1 << 30 : 0) | (up ? 1 << 31 : 0);
  const messages = [{ message: (up ? KEY_UP : KEY_DOWN) + system, wide: key, extra }];
  if (up) return messages;
  const control = { Enter: 13, Backspace: 8, Tab: 9, Escape: 27 }[event.key];
  const typed = control ? String.fromCharCode(control) : [...event.key].length === 1 && (!event.ctrlKey || event.altKey) ? event.key : '';
  for (let i = 0; i < typed.length; i++) messages.push({ message: CHARACTER + system, wide: typed.charCodeAt(i), extra });
  return messages;
}

// send() gets each message.
export function listen(canvas, send) {
  let pointer;
  const pass = (translate) => (event) => translate(event).forEach(send);
  canvas.addEventListener('pointerdown', (event) => (pointer = event.pointerId));
  for (const type of ['mousemove', 'mousedown', 'mouseup']) canvas.addEventListener(type, pass(mouse));
  canvas.addEventListener('wheel', (event) => {
    event.preventDefault();
    pass(mouse)(event);
  }, { passive: false });
  canvas.addEventListener('contextmenu', (event) => event.preventDefault());
  for (const type of ['keydown', 'keyup']) {
    canvas.addEventListener(type, (event) => {
      // Reloading, the full screen, the browser's tools and its shortcuts still work.
      if (!/^F(5|11|12)$/.test(event.key) && !event.ctrlKey && !event.metaKey) event.preventDefault();
      pass(keyboard)(event);
    });
  }
  canvas.addEventListener('focus', () => [ACTIVATE_APP, SET_FOCUS].forEach((message) => send({ message, wide: message === ACTIVATE_APP ? 1 : 0, extra: 0 })));
  canvas.addEventListener('blur', () => [KILL_FOCUS, ACTIVATE_APP].forEach((message) => send({ message, wide: 0, extra: 0 })));
  // Whether the canvas gets the mouse outside it too
  return (capture) => {
    if (capture) canvas.setPointerCapture(pointer);
    else if (canvas.hasPointerCapture(pointer)) canvas.releasePointerCapture(pointer);
  };
}
