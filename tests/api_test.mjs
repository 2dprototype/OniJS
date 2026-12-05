import { test, atest, eq, near, throws, px, mk, done } from './lib.mjs';

// ---- state & style serialisation
test('default state', () => {
  const [, c] = mk();
  eq(c.fillStyle, '#000000'); eq(c.strokeStyle, '#000000'); eq(c.globalAlpha, 1); eq(c.lineWidth, 1);
  eq(c.lineCap, 'butt'); eq(c.lineJoin, 'miter'); eq(c.miterLimit, 10); eq(c.globalCompositeOperation, 'source-over');
  eq(c.font, '10px sans-serif'); eq(c.textAlign, 'start'); eq(c.textBaseline, 'alphabetic'); eq(c.imageSmoothingEnabled, true);
});
test('color serialisation', () => {
  const [, c] = mk();
  c.fillStyle = 'red'; eq(c.fillStyle, '#ff0000');
  c.fillStyle = '#ABC'; eq(c.fillStyle, '#aabbcc');
  c.fillStyle = 'rgba(255, 0, 0, 0.5)'; eq(c.fillStyle, 'rgba(255, 0, 0, 0.5)');
  c.fillStyle = 'hsl(120, 100%, 50%)'; eq(c.fillStyle, '#00ff00');
  c.fillStyle = 'rgb(0 128 255 / 50%)'; eq(c.fillStyle, 'rgba(0, 128, 255, 0.5)');
  c.fillStyle = 'transparent'; eq(c.fillStyle, 'rgba(0, 0, 0, 0)');
  c.fillStyle = '#123'; c.fillStyle = 'not a color'; eq(c.fillStyle, '#112233', 'invalid color ignored');
  c.fillStyle = 'RebeccaPurple'; eq(c.fillStyle, '#663399');
});
test('save/restore', () => {
  const [, c] = mk();
  c.fillStyle = 'red'; c.lineWidth = 5; c.translate(10, 20); c.save();
  c.fillStyle = 'blue'; c.lineWidth = 9; c.translate(5, 5);
  c.restore();
  eq(c.fillStyle, '#ff0000'); eq(c.lineWidth, 5); eq(c.getTransform().e, 10); eq(c.getTransform().f, 20);
  c.restore(); c.restore(); eq(c.lineWidth, 5, 'extra restore is a no-op');
});
test('invalid property values ignored', () => {
  const [, c] = mk();
  c.globalAlpha = 2; eq(c.globalAlpha, 1); c.globalAlpha = -1; eq(c.globalAlpha, 1); c.globalAlpha = NaN; eq(c.globalAlpha, 1);
  c.lineWidth = 0; eq(c.lineWidth, 1); c.lineWidth = -3; eq(c.lineWidth, 1);
  c.lineCap = 'bogus'; eq(c.lineCap, 'butt'); c.globalCompositeOperation = 'nope'; eq(c.globalCompositeOperation, 'source-over');
  c.font = 'garbage'; eq(c.font, '10px sans-serif');
});

// ---- rects & pixels
test('fillRect exact pixels', () => {
  const [, c] = mk();
  c.fillStyle = '#ff0000'; c.fillRect(10, 10, 20, 20);
  eq(px(c, 15, 15), [255, 0, 0, 255]); eq(px(c, 9, 15), [0, 0, 0, 0]); eq(px(c, 30, 15), [0, 0, 0, 0]); eq(px(c, 29, 29), [255, 0, 0, 255]);
});
test('fillRect antialiased edge', () => {
  const [, c] = mk();
  c.fillStyle = '#000'; c.fillRect(10.5, 10, 10, 10);
  near(px(c, 10, 15), [0, 0, 0, 128], 2);
});
test('clearRect', () => {
  const [, c] = mk();
  c.fillStyle = 'blue'; c.fillRect(0, 0, 100, 100); c.clearRect(10, 10, 10, 10);
  eq(px(c, 12, 12), [0, 0, 0, 0]); eq(px(c, 25, 25), [0, 0, 255, 255]);
});
test('globalAlpha blend', () => {
  const [, c] = mk();
  c.fillStyle = '#fff'; c.fillRect(0, 0, 10, 10); c.globalAlpha = 0.5; c.fillStyle = '#000'; c.fillRect(0, 0, 10, 10);
  near(px(c, 5, 5), [127, 127, 127, 255], 2);
});
test('non-finite args are ignored', () => {
  const [, c] = mk();
  c.fillRect(NaN, 0, 10, 10); c.fillRect(0, 0, Infinity, 10); c.moveTo(NaN, 1); c.translate(Infinity, 0);
  eq(c.getTransform().e, 0); eq(px(c, 5, 5), [0, 0, 0, 0]);
});
test('missing args throw TypeError', () => { const [, c] = mk(); throws(() => c.fillRect(1, 2), 'TypeError'); throws(() => c.arc(1), 'TypeError'); });

// ---- transforms
test('transform math', () => {
  const [, c] = mk();
  c.translate(10, 20); c.scale(2, 3);
  let m = c.getTransform(); eq([m.a, m.d, m.e, m.f], [2, 3, 10, 20]);
  c.setTransform(1, 0, 0, 1, 5, 5); c.rotate(Math.PI / 2); m = c.getTransform(); near([m.a, m.b, m.c, m.d], [0, 1, -1, 0], 1e-9);
  c.resetTransform(); eq(c.getTransform().isIdentity, true);
  c.setTransform(new DOMMatrix([2, 0, 0, 2, 1, 1])); eq(c.getTransform().a, 2);
});
test('translated fill', () => { const [, c] = mk(); c.translate(50, 50); c.fillStyle = '#0f0'; c.fillRect(0, 0, 10, 10); eq(px(c, 55, 55), [0, 255, 0, 255]); eq(px(c, 5, 5), [0, 0, 0, 0]); });
test('path stays anchored when CTM changes (spec behaviour)', () => {
  const [, c] = mk();
  c.save(); c.translate(50, 50); c.beginPath(); c.rect(0, 0, 20, 20); c.restore();
  c.fillStyle = '#f00'; c.fill();
  eq(px(c, 60, 60), [255, 0, 0, 255]); eq(px(c, 10, 10), [0, 0, 0, 0]);
});
test('stroke width unaffected by later transform of path creation', () => {
  const [, c] = mk();
  c.save(); c.scale(4, 1); c.beginPath(); c.arc(10, 50, 5, 0, Math.PI * 2); c.closePath(); c.restore();
  c.lineWidth = 4; c.stroke(); // circle drawn as ellipse, uniform 4px line
  // ellipse center (40,50) rx=20 ry=5: right edge x=60, top edge y=45; line is 4px wide in device space
  eq(px(c, 59, 50)[3], 255); eq(px(c, 63, 50)[3], 0); eq(px(c, 40, 46)[3], 255); eq(px(c, 40, 48)[3], 0);
});

// ---- paths
test('arc fill & isPointInPath', () => {
  const [, c] = mk();
  c.beginPath(); c.arc(50, 50, 20, 0, Math.PI * 2);
  eq(c.isPointInPath(50, 50), true); eq(c.isPointInPath(5, 5), false); eq(c.isPointInPath(50, 31), true); eq(c.isPointInPath(50, 29), false);
});
test('even-odd vs nonzero', () => {
  const [, c] = mk();
  const p = new Path2D(); p.rect(0, 0, 100, 100); p.rect(25, 25, 50, 50);
  c.fillStyle = '#f00'; c.fill(p, 'evenodd'); eq(px(c, 50, 50), [0, 0, 0, 0]); eq(px(c, 10, 10), [255, 0, 0, 255]);
  c.fill(p, 'nonzero'); eq(px(c, 50, 50), [255, 0, 0, 255]);
  eq(c.isPointInPath(p, 50, 50, 'evenodd'), false); eq(c.isPointInPath(p, 50, 50), true);
});
test('Path2D from SVG string', () => {
  const [, c] = mk();
  const p = new Path2D('M10 10 H 90 V 90 H 10 Z');
  c.fillStyle = '#00f'; c.fill(p); eq(px(c, 50, 50), [0, 0, 255, 255]); eq(px(c, 5, 50), [0, 0, 0, 0]);
  const q = new Path2D('M 50 10 A 40 40 0 1 1 49.9 10 Z'); c.fillStyle = '#0f0'; c.fill(q); eq(px(c, 50, 50)[1], 255);
});
test('Path2D.addPath with matrix', () => {
  const [, c] = mk();
  const a = new Path2D(); a.rect(0, 0, 10, 10); const b = new Path2D(); b.addPath(a, new DOMMatrix().translate(40, 40));
  c.fillStyle = '#f0f'; c.fill(b); eq(px(c, 45, 45), [255, 0, 255, 255]); eq(px(c, 5, 5), [0, 0, 0, 0]);
});
test('rect, roundRect, closePath', () => {
  const [, c] = mk();
  c.beginPath(); c.roundRect(10, 10, 60, 60, 20); c.fillStyle = '#000'; c.fill();
  eq(px(c, 11, 11)[3], 0, 'rounded corner is empty'); eq(px(c, 40, 40)[3], 255);
  throws(() => c.roundRect(0, 0, 10, 10, -5), 'RangeError');
});
test('arc negative radius throws IndexSizeError', () => { const [, c] = mk(); throws(() => c.arc(0, 0, -1, 0, 1), 'IndexSizeError'); throws(() => c.ellipse(0, 0, -1, 1, 0, 0, 1), 'IndexSizeError'); });
test('arcTo and quadraticCurveTo build geometry', () => {
  const [, c] = mk();
  c.beginPath(); c.moveTo(10, 10); c.arcTo(90, 10, 90, 90, 30); c.lineTo(90, 90); c.lineTo(10, 90); c.closePath();
  c.fillStyle = '#000'; c.fill(); eq(px(c, 50, 50)[3], 255); eq(px(c, 89, 11)[3], 0, 'corner trimmed by arcTo');
});
test('clip', () => {
  const [, c] = mk();
  c.save(); c.beginPath(); c.rect(20, 20, 30, 30); c.clip(); c.fillStyle = '#f00'; c.fillRect(0, 0, 100, 100); c.restore();
  eq(px(c, 30, 30), [255, 0, 0, 255]); eq(px(c, 10, 10), [0, 0, 0, 0]); eq(px(c, 60, 60), [0, 0, 0, 0]);
  c.fillRect(0, 0, 5, 5); eq(px(c, 2, 2)[3], 255, 'clip restored');
});
test('circular clip is antialiased and intersects', () => {
  const [, c] = mk();
  c.beginPath(); c.arc(50, 50, 30, 0, Math.PI * 2); c.clip(); c.beginPath(); c.rect(50, 0, 50, 100); c.clip();
  c.fillStyle = '#000'; c.fillRect(0, 0, 100, 100);
  eq(px(c, 60, 50)[3], 255); eq(px(c, 40, 50)[3], 0); eq(px(c, 95, 50)[3], 0);
});

// ---- strokes
test('stroke geometry', () => {
  const [, c] = mk();
  c.lineWidth = 10; c.strokeStyle = '#000'; c.beginPath(); c.moveTo(10, 50); c.lineTo(90, 50); c.stroke();
  eq(px(c, 50, 46)[3], 255); eq(px(c, 50, 54)[3], 255); eq(px(c, 50, 44)[3], 0); eq(px(c, 5, 50)[3], 0, 'butt cap');
  c.clearRect(0, 0, 100, 100); c.lineCap = 'square'; c.stroke(); eq(px(c, 7, 50)[3], 255, 'square cap');
  c.clearRect(0, 0, 100, 100); c.lineCap = 'round'; c.stroke(); eq(px(c, 6, 50)[3], 255, 'round cap'); eq(px(c, 5, 46)[3] < 255, true);
});
test('line dash', () => {
  const [, c] = mk();
  c.setLineDash([10, 10]); eq(c.getLineDash(), [10, 10]); c.setLineDash([5]); eq(c.getLineDash(), [5, 5]);
  c.setLineDash([-1, 2]); eq(c.getLineDash(), [5, 5], 'negative ignored');
  c.setLineDash([10, 10]); c.lineWidth = 4; c.beginPath(); c.moveTo(0, 50); c.lineTo(100, 50); c.stroke();
  eq(px(c, 5, 50)[3], 255); eq(px(c, 15, 50)[3], 0); eq(px(c, 25, 50)[3], 255);
  c.clearRect(0, 0, 100, 100); c.lineDashOffset = 10; c.stroke(); eq(px(c, 5, 50)[3], 0); eq(px(c, 15, 50)[3], 255);
});
test('strokeRect', () => { const [, c] = mk(); c.lineWidth = 4; c.strokeStyle = '#f00'; c.strokeRect(20, 20, 40, 40); eq(px(c, 20, 40), [255, 0, 0, 255]); eq(px(c, 40, 40)[3], 0); });
test('miter limit falls back to bevel', () => {
  const [, c] = mk(); c.lineWidth = 10; c.miterLimit = 1; c.lineJoin = 'miter';
  c.beginPath(); c.moveTo(10, 90); c.lineTo(50, 10); c.lineTo(90, 90); c.stroke(); eq(px(c, 50, 4)[3], 0, 'no miter spike');
  c.clearRect(0, 0, 100, 100); c.miterLimit = 20; c.stroke(); eq(px(c, 50, 4)[3], 255, 'miter spike');
});

// ---- gradients & patterns
test('linear gradient', () => {
  const [, c] = mk(); const g = c.createLinearGradient(0, 0, 100, 0); g.addColorStop(0, '#000'); g.addColorStop(1, '#fff');
  c.fillStyle = g; c.fillRect(0, 0, 100, 10);
  near(px(c, 0, 5), [1, 1, 1, 255], 4); near(px(c, 50, 5), [128, 128, 128, 255], 4); near(px(c, 99, 5), [254, 254, 254, 255], 4);
});
test('radial and conic gradients', () => {
  const [, c] = mk(); const g = c.createRadialGradient(50, 50, 0, 50, 50, 50); g.addColorStop(0, '#fff'); g.addColorStop(1, '#000');
  c.fillStyle = g; c.fillRect(0, 0, 100, 100); near(px(c, 50, 50), [255, 255, 255, 255], 6); near(px(c, 50, 99), [5, 5, 5, 255], 8);
  const k = c.createConicGradient(0, 50, 50); k.addColorStop(0, 'red'); k.addColorStop(0.5, 'red'); k.addColorStop(0.5, 'blue'); k.addColorStop(1, 'blue');
  c.fillStyle = k; c.fillRect(0, 0, 100, 100); eq(px(c, 80, 60), [255, 0, 0, 255]); eq(px(c, 20, 40), [0, 0, 255, 255]);
});
test('gradient errors', () => {
  const [, c] = mk(); const g = c.createLinearGradient(0, 0, 1, 1);
  throws(() => g.addColorStop(2, 'red'), 'IndexSizeError'); throws(() => g.addColorStop(0.5, 'zzz'), 'SyntaxError');
  throws(() => c.createRadialGradient(0, 0, -1, 0, 0, 1), 'IndexSizeError');
  eq(c.createLinearGradient(0, 0, 0, 0) instanceof CanvasGradient, true);
});
test('gradient as fillStyle roundtrip', () => { const [, c] = mk(); const g = c.createLinearGradient(0, 0, 1, 1); c.fillStyle = g; eq(c.fillStyle instanceof CanvasGradient, true); });
test('pattern repeat', () => {
  const [, c] = mk(); const [t, tc] = mk(4, 4); tc.fillStyle = '#f00'; tc.fillRect(0, 0, 2, 4); tc.fillStyle = '#00f'; tc.fillRect(2, 0, 2, 4);
  const p = c.createPattern(t, 'repeat'); c.fillStyle = p; c.fillRect(0, 0, 100, 100);
  eq(px(c, 0, 0), [255, 0, 0, 255]); eq(px(c, 3, 0), [0, 0, 255, 255]); eq(px(c, 4, 0), [255, 0, 0, 255]); eq(px(c, 99, 50), [0, 0, 255, 255]);
  const q = c.createPattern(t, 'no-repeat'); c.clearRect(0, 0, 100, 100); c.fillStyle = q; c.fillRect(0, 0, 100, 100); eq(px(c, 1, 1), [255, 0, 0, 255]); eq(px(c, 10, 10)[3], 0);
});

// ---- compositing & shadows
test('composite operations', () => {
  const ops = { 'source-over': [0, 255, 0, 255], 'destination-over': [255, 0, 0, 255], 'source-in': [0, 255, 0, 255], 'destination-out': [0, 0, 0, 0],
    'copy': [0, 255, 0, 255], 'xor': [0, 0, 0, 0], 'lighter': [255, 255, 0, 255], 'multiply': [0, 0, 0, 255], 'screen': [255, 255, 0, 255] };
  for (const [op, want] of Object.entries(ops)) {
    const [, c] = mk(10, 10); c.fillStyle = '#f00'; c.fillRect(0, 0, 10, 10); c.globalCompositeOperation = op; c.fillStyle = '#0f0'; c.fillRect(0, 0, 10, 10);
    eq(px(c, 5, 5), want, op);
  }
});
test('copy/source-in clear outside the shape', () => {
  const [, c] = mk(20, 20); c.fillStyle = '#f00'; c.fillRect(0, 0, 20, 20); c.globalCompositeOperation = 'copy'; c.fillStyle = '#0f0'; c.fillRect(5, 5, 5, 5);
  eq(px(c, 7, 7), [0, 255, 0, 255]); eq(px(c, 15, 15), [0, 0, 0, 0]);
});
test('source-atop', () => { const [, c] = mk(20, 20); c.fillStyle = '#f00'; c.fillRect(0, 0, 10, 20); c.globalCompositeOperation = 'source-atop'; c.fillStyle = '#00f'; c.fillRect(0, 0, 20, 20); eq(px(c, 5, 5), [0, 0, 255, 255]); eq(px(c, 15, 5), [0, 0, 0, 0]); });
test('shadow', () => {
  const [, c] = mk(); c.shadowColor = '#000'; c.shadowOffsetX = 20; c.shadowOffsetY = 20; c.fillStyle = '#f00'; c.fillRect(10, 10, 20, 20);
  eq(px(c, 40, 40), [0, 0, 0, 255]); eq(px(c, 15, 15), [255, 0, 0, 255]); eq(px(c, 55, 55)[3], 0);
  c.clearRect(0, 0, 100, 100); c.shadowBlur = 10; c.shadowOffsetX = 0; c.shadowOffsetY = 0; c.fillRect(40, 40, 20, 20);
  const a = px(c, 38, 50)[3]; if (!(a > 0 && a < 255)) throw new Error('blurred shadow alpha = ' + a);
});

// ---- image data / drawImage
test('ImageData basics', () => {
  const d = new ImageData(2, 3); eq([d.width, d.height, d.data.length], [2, 3, 24]);
  throws(() => new ImageData(0, 1), 'IndexSizeError');
  const e = new ImageData(new Uint8ClampedArray(16), 2); eq(e.height, 2);
});
test('put/getImageData roundtrip, non-premultiplied', () => {
  const [, c] = mk(4, 4); const d = new ImageData(new Uint8ClampedArray([200, 100, 50, 128, 0, 0, 0, 0, 255, 255, 255, 255, 10, 20, 30, 255]), 2, 2);
  c.putImageData(d, 0, 0); const g = c.getImageData(0, 0, 2, 2).data;
  near(g, [200, 100, 50, 128], 2); eq([...g.slice(8, 12)], [255, 255, 255, 255]); eq([...g.slice(12, 16)], [10, 20, 30, 255]);
});
test('getImageData out of bounds is transparent; zero size throws', () => {
  const [, c] = mk(4, 4); c.fillStyle = '#fff'; c.fillRect(0, 0, 4, 4); const d = c.getImageData(-2, -2, 4, 4).data;
  eq(d[3], 0); eq([...d.slice(40, 44)], [255, 255, 255, 255]); throws(() => c.getImageData(0, 0, 0, 5), 'IndexSizeError');
});
test('drawImage variants', () => {
  const [src, s] = mk(10, 10); s.fillStyle = '#f00'; s.fillRect(0, 0, 5, 10); s.fillStyle = '#00f'; s.fillRect(5, 0, 5, 10);
  const [, c] = mk(40, 40); c.drawImage(src, 0, 0); eq(px(c, 2, 2), [255, 0, 0, 255]); eq(px(c, 7, 2), [0, 0, 255, 255]);
  c.drawImage(src, 20, 0, 20, 20); eq(px(c, 24, 10), [255, 0, 0, 255]); eq(px(c, 35, 10), [0, 0, 255, 255]);
  c.drawImage(src, 5, 0, 5, 10, 0, 20, 10, 10); eq(px(c, 2, 25), [0, 0, 255, 255]);
});
test('drawImage with smoothing off is nearest', () => {
  const [src, s] = mk(2, 1); s.fillStyle = '#fff'; s.fillRect(0, 0, 1, 1);
  const [, c] = mk(20, 10); c.imageSmoothingEnabled = false; c.drawImage(src, 0, 0, 20, 10); eq(px(c, 9, 5), [255, 255, 255, 255]); eq(px(c, 10, 5)[3], 0);
});
test('drawImage onto itself', () => { const [cv, c] = mk(20, 10); c.fillStyle = '#f00'; c.fillRect(0, 0, 10, 10); c.drawImage(cv, 10, 0); eq(px(c, 15, 5), [255, 0, 0, 255]); });
test('drawImage rejects bad source', () => { const [, c] = mk(); throws(() => c.drawImage({}, 0, 0), 'TypeError'); });

// ---- text
test('measureText & fillText', () => {
  const [, c] = mk(200, 60); c.font = '20px sans-serif'; const m = c.measureText('Hello'); if (!(m.width > 30 && m.width < 80)) throw new Error('width ' + m.width);
  c.font = '40px sans-serif'; if (!(c.measureText('Hello').width > m.width * 1.9)) throw new Error('size scaling');
  c.fillStyle = '#000'; c.fillText('Hello', 10, 40); let ink = 0; const d = c.getImageData(0, 0, 200, 60).data; for (let i = 3; i < d.length; i += 4) if (d[i]) ink++;
  if (ink < 200) throw new Error('no text rendered');
  c.clearRect(0, 0, 200, 60); c.textAlign = 'right'; c.fillText('Hi', 100, 40); eq(px(c, 120, 30)[3], 0); eq(c.measureText('').width, 0);
});
test('font parsing', () => {
  const [, c] = mk(); for (const f of ['bold 16px Arial', 'italic 700 12pt "Times New Roman", serif', '2em monospace', '12px/1.5 sans-serif']) { c.font = f; eq(c.font, f); }
});

// ---- canvas element
test('canvas size & reset', () => {
  const c = new OffscreenCanvas(30, 20); const x = c.getContext('2d'); x.fillRect(0, 0, 30, 20); x.fillStyle = 'red'; c.width = 40; eq([c.width, c.height], [40, 20]); eq(x.fillStyle, '#000000'); eq(px(x, 5, 5), [0, 0, 0, 0]);
  eq(c.getContext('2d'), x, 'same context object'); eq(c.getContext('webgl'), null); eq(x.canvas, c);
});
test('toDataURL', () => { const [c, x] = mk(8, 8); x.fillRect(0, 0, 8, 8); const u = c.toDataURL(); eq(u.startsWith('data:image/png;base64,'), true); eq(c.toDataURL('image/jpeg', 0.8).startsWith('data:image/jpeg'), true); });
test('opaque canvas (alpha:false)', () => { const c = new OffscreenCanvas(4, 4); const x = c.getContext('2d', { alpha: false }); eq(px(x, 1, 1), [0, 0, 0, 255]); });
test('DOMMatrix', () => { const m = new DOMMatrix().translate(10, 5).scale(2); const p = m.transformPoint({ x: 1, y: 1 }); eq([p.x, p.y], [12, 7]); eq(m.inverse().multiply(m).isIdentity, true); });

// ---- async: Image load, toBlob, createImageBitmap, rAF, timers
await atest('Image from data URL + drawImage', async () => {
  const [c, x] = mk(6, 6); x.fillStyle = '#0f0'; x.fillRect(0, 0, 6, 6);
  const img = new Image(); const loaded = new Promise((r, j) => { img.onload = r; img.onerror = j; }); img.src = c.toDataURL(); await loaded;
  eq([img.width, img.height, img.complete], [6, 6, true]);
  const [, d] = mk(10, 10); d.drawImage(img, 2, 2); eq(px(d, 4, 4), [0, 255, 0, 255]); eq(px(d, 1, 1)[3], 0);
});
await atest('createImageBitmap & convertToBlob', async () => {
  const [c, x] = mk(6, 6); x.fillStyle = '#f00'; x.fillRect(0, 0, 6, 6);
  const blob = await c.convertToBlob(); eq(blob.type, 'image/png'); const bmp = await createImageBitmap(blob); eq([bmp.width, bmp.height], [6, 6]);
  const [, d] = mk(6, 6); d.drawImage(bmp, 0, 0); eq(px(d, 3, 3), [255, 0, 0, 255]);
  const part = await createImageBitmap(c, 1, 1, 3, 3); eq(part.width, 3);
});
await atest('timers ordering', async () => {
  const log = []; setTimeout(() => log.push('t20'), 20); setTimeout(() => log.push('t0'), 0); queueMicrotask(() => log.push('micro')); Promise.resolve().then(() => log.push('then'));
  const iv = setInterval(() => log.push('iv'), 5); await new Promise((r) => setTimeout(r, 32)); clearInterval(iv); const n = log.filter((x) => x === 'iv').length;
  eq(log.slice(0, 3), ['micro', 'then', 't0']); if (n < 3 || n > 6) throw new Error('interval count ' + n); eq(log.includes('t20'), true);
});
await atest('requestAnimationFrame', async () => {
  const ts = []; await new Promise((r) => { const f = (t) => { ts.push(t); ts.length < 4 ? requestAnimationFrame(f) : r(); }; requestAnimationFrame(f); });
  eq(ts.length, 4); if (!(ts[3] > ts[0])) throw new Error('timestamps not increasing'); const id = requestAnimationFrame(() => { throw new Error('should be cancelled'); }); cancelAnimationFrame(id);
  await new Promise((r) => setTimeout(r, 40));
});
await atest('global canvas & document compat', async () => {
  const c = document.getElementById('anything'); eq(c, canvas); const x = c.getContext('2d'); x.fillStyle = '#0ff'; x.fillRect(0, 0, 4, 4); eq(px(x, 1, 1), [0, 255, 255, 255]);
  const el = document.createElement('canvas'); eq(el.width, 300); eq(el instanceof HTMLCanvasElement, true);
  let got = 0; canvas.addEventListener('mousedown', (e) => { got = e.clientX; }); __oniDispatch({ type: 'mousedown', x: 7, y: 8, dx: 0, dy: 0, button: 0, buttons: 1, mods: 0 }); eq(got, 7);
});
done('api_test');
