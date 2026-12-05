// Full SDL window control demo (600x420)
import { canvas } from 'canvas';
import oni from 'oni';

const W = 600, H = 420;
canvas.width = W;
canvas.height = H;
oni.setSize(W, H);
oni.setMinSize(400, 280);
oni.setTitle('OniJS — Window Control (600x420)');

const ctx = canvas.getContext('2d');
let bordered = true;
let topMost = false;
let opacity = 1.0;
let cursorIdx = 0;
const cursors = ['default', 'pointer', 'crosshair', 'text', 'move'];
let lastEvent = 'Click a button or press keys (F/B/T/O/C/V)';

const buttons = [
  { label: 'Fullscreen (F)', x: 24, y: 80, w: 170, h: 42, act: () => oni.setFullscreen(!oni.isFullscreen()) },
  { label: 'Borderless (B)', x: 214, y: 80, w: 170, h: 42, act: () => { bordered = !bordered; oni.setBordered(bordered); } },
  { label: 'Always On Top (T)', x: 404, y: 80, w: 170, h: 42, act: () => { topMost = !topMost; oni.setAlwaysOnTop(topMost); } },
  { label: 'Opacity 75%/100% (O)', x: 24, y: 140, w: 170, h: 42, act: () => { opacity = opacity < 0.9 ? 1.0 : 0.75; oni.setOpacity(opacity); } },
  { label: 'Cycle Cursor (C)', x: 214, y: 140, w: 170, h: 42, act: () => { cursorIdx = (cursorIdx + 1) % cursors.length; oni.setCursor(cursors[cursorIdx]); } },
  { label: 'Copy + Paste (V)', x: 404, y: 140, w: 170, h: 42, act: () => { oni.setClipboard('Hello from OniJS!'); lastEvent = 'Clipboard: ' + oni.getClipboard(); } },
  { label: 'Minimize', x: 24, y: 200, w: 170, h: 42, act: () => oni.minimize() },
  { label: 'Maximize', x: 214, y: 200, w: 170, h: 42, act: () => oni.maximize() },
  { label: 'Restore 600x420', x: 404, y: 200, w: 170, h: 42, act: () => { oni.restore(); oni.setSize(600, 420); } },
];

let mx = -1, my = -1;
function render() {
  const cw = canvas.width, ch = canvas.height;
  ctx.fillStyle = '#0f172a';
  ctx.fillRect(0, 0, cw, ch);

  ctx.fillStyle = '#f8fafc';
  ctx.font = 'bold 20px sans-serif';
  ctx.fillText('SDL3 Window Controls', 24, 42);
  ctx.font = '13px sans-serif';
  ctx.fillStyle = '#94a3b8';
  ctx.fillText(`Size: ${cw}x${ch} | Scale: ${devicePixelRatio.toFixed(2)} | Cursor: ${cursors[cursorIdx]}`, 24, 62);

  for (const b of buttons) {
    const hover = mx >= b.x && mx <= b.x + b.w && my >= b.y && my <= b.y + b.h;
    ctx.fillStyle = hover ? '#3b82f6' : '#1e293b';
    ctx.beginPath();
    ctx.roundRect(b.x, b.y, b.w, b.h, 8);
    ctx.fill();
    ctx.strokeStyle = '#334155';
    ctx.stroke();
    ctx.fillStyle = '#f8fafc';
    ctx.font = '13px sans-serif';
    ctx.textAlign = 'center';
    ctx.textBaseline = 'middle';
    ctx.fillText(b.label, b.x + b.w / 2, b.y + b.h / 2);
  }
  ctx.textAlign = 'left';
  ctx.textBaseline = 'alphabetic';

  ctx.fillStyle = '#38bdf8';
  ctx.font = '14px sans-serif';
  ctx.fillText(lastEvent, 24, 290);
  ctx.fillStyle = '#64748b';
  ctx.font = '12px sans-serif';
  ctx.fillText('Try resizing, moving, or dropping a file onto the window!', 24, 320);
}

canvas.addEventListener('mousemove', (e) => { mx = e.offsetX; my = e.offsetY; render(); });
canvas.addEventListener('mousedown', (e) => {
  for (const b of buttons) {
    if (e.offsetX >= b.x && e.offsetX <= b.x + b.w && e.offsetY >= b.y && e.offsetY <= b.y + b.h) {
      lastEvent = 'Clicked: ' + b.label;
      b.act();
      render();
      break;
    }
  }
});
canvas.addEventListener('dropfile', (e) => { lastEvent = 'Dropped file: ' + e.data; render(); });
window.addEventListener('resize', () => { lastEvent = `Resized to ${canvas.width}x${canvas.height}`; render(); });
window.addEventListener('keydown', (e) => {
  const k = e.key.toLowerCase();
  if (k === 'f') buttons[0].act();
  else if (k === 'b') buttons[1].act();
  else if (k === 't') buttons[2].act();
  else if (k === 'o') buttons[3].act();
  else if (k === 'c') buttons[4].act();
  else if (k === 'v') buttons[5].act();
  else if (k === 'escape') oni.quit(0);
  render();
});

render();
