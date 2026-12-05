import sdl from 'sdl';

const assert = {
  ok(v, msg) { if (!v) throw new Error(msg || 'assertion failed'); },
  equal(a, b, msg) { if (a !== b) throw new Error(msg || `${a} !== ${b}`); },
};

let passed = 0, failed = 0;
function test(name, fn) {
  try { fn(); passed++; }
  catch (e) { failed++; console.error('FAIL', name + ':', e.message || e); }
}

test('Canvas 2D filter save/restore/reset & validation', () => {
  const c = new OffscreenCanvas(64, 64);
  const ctx = c.getContext('2d');
  assert.equal(ctx.filter, 'none');
  ctx.filter = 'blur(2px) brightness(150%)';
  assert.equal(ctx.filter, 'blur(2px) brightness(150%)');
  ctx.filter = 'not-a-valid-filter(10px)';
  assert.equal(ctx.filter, 'blur(2px) brightness(150%)');
  ctx.save();
  ctx.filter = 'invert(100%)';
  assert.equal(ctx.filter, 'invert(100%)');
  ctx.restore();
  assert.equal(ctx.filter, 'blur(2px) brightness(150%)');
  ctx.reset();
  assert.equal(ctx.filter, 'none');
});

test('Canvas 2D filter pixel effects (invert & grayscale & blur)', () => {
  const c = new OffscreenCanvas(32, 32);
  const ctx = c.getContext('2d');
  ctx.filter = 'invert(100%)';
  ctx.fillStyle = 'rgb(255, 0, 0)';
  ctx.fillRect(4, 4, 16, 16);
  const px = ctx.getImageData(10, 10, 1, 1).data;
  assert.ok(px[0] < 10 && px[1] > 245 && px[2] > 245 && px[3] === 255, `got ${px}`);

  ctx.clearRect(0, 0, 32, 32);
  ctx.filter = 'blur(2px)';
  ctx.fillStyle = '#ffffff';
  ctx.fillRect(8, 8, 16, 16);
  const edge = ctx.getImageData(7, 16, 1, 1).data;
  assert.ok(edge[3] > 0 && edge[3] < 255, `expected blurred edge alpha, got ${edge[3]}`);
});

test('Canvas 2D wordSpacing & small-caps', () => {
  const c = new OffscreenCanvas(200, 50);
  const ctx = c.getContext('2d');
  ctx.font = '20px sans-serif';
  const w0 = ctx.measureText('a b').width;
  ctx.wordSpacing = '20px';
  const w1 = ctx.measureText('a b').width;
  assert.ok(Math.abs((w1 - w0) - 20) < 0.5, `w0=${w0} w1=${w1}`);
  ctx.fontVariantCaps = 'small-caps';
  assert.equal(ctx.fontVariantCaps, 'small-caps');
  ctx.fillText('Hello', 10, 30);
});

test('Canvas 2D imageSmoothingQuality high', () => {
  const src = new OffscreenCanvas(4, 4);
  const sctx = src.getContext('2d');
  sctx.fillStyle = '#ff0000'; sctx.fillRect(0, 0, 2, 4);
  sctx.fillStyle = '#0000ff'; sctx.fillRect(2, 0, 2, 4);
  const dst = new OffscreenCanvas(32, 32);
  const dctx = dst.getContext('2d');
  dctx.imageSmoothingEnabled = true;
  dctx.imageSmoothingQuality = 'high';
  dctx.drawImage(src, 0, 0, 32, 32);
  const mid = dctx.getImageData(16, 16, 1, 1).data;
  assert.ok(mid[0] > 50 && mid[2] > 50, `expected blended bicubic pixel, got ${mid}`);
});

test('OniJS window control API exists', () => {
  for (const fn of ['setFullscreen', 'isFullscreen', 'setBordered', 'setResizable',
    'setAlwaysOnTop', 'setPosition', 'getPosition', 'setSize', 'setMinSize', 'setMaxSize',
    'setOpacity', 'minimize', 'maximize', 'restore', 'show', 'hide', 'focus',
    'setVsync', 'setCursorVisible', 'setCursor', 'setRelativeMouse',
    'getClipboard', 'setClipboard', 'getDisplayScale']) {
    assert.equal(typeof OniJS[fn], 'function', `OniJS.${fn} missing`);
  }
});

test('sdl.* core & surface & window/renderer API', () => {
  assert.ok(sdl && typeof sdl === 'object');
  const ver = sdl.getVersion();
  assert.ok(ver.major === 3, `expected SDL3, got ${JSON.stringify(ver)}`);
  assert.ok(sdl.init(sdl.INIT_VIDEO | sdl.INIT_EVENTS));
  const surf = sdl.createSurface(16, 16, sdl.PIXELFORMAT_ABGR8888);
  assert.ok(surf !== null);
  sdl.destroySurface(surf);
  const displays = sdl.getDisplays();
  assert.ok(Array.isArray(displays));
  const kb = sdl.getKeyboardState();
  assert.ok(Array.isArray(kb) && kb.length > 0);
  const wr = sdl.createWindowAndRenderer('OniJS SDL Test', 160, 120, sdl.WINDOW_HIDDEN);
  assert.ok(wr && wr.window && wr.renderer);
  assert.ok(sdl.setRenderDrawColor(wr.renderer, 30, 120, 200, 255));
  assert.ok(sdl.renderClear(wr.renderer));
  assert.ok(sdl.renderFillRect(wr.renderer, { x: 10, y: 10, w: 40, h: 40 }));
  assert.ok(sdl.renderPresent(wr.renderer));
  sdl.destroyRenderer(wr.renderer);
  sdl.destroyWindow(wr.window);
});

console.log(`features_test: ${passed} passed, ${failed} failed`);
if (failed) process.exit(1);
