// Feature showcase: renders a poster and saves it. Run: oni --headless examples/showcase.js
const W = 1000, H = 640, c = new OffscreenCanvas(W, H), x = c.getContext('2d');
x.fillStyle = '#faf7f2'; x.fillRect(0, 0, W, H);
const card = (px, py, w, h, title, draw) => {
  x.save(); x.shadowColor = 'rgba(0,0,0,.18)'; x.shadowBlur = 18; x.shadowOffsetY = 6; x.fillStyle = '#fff';
  x.beginPath(); x.roundRect(px, py, w, h, 14); x.fill(); x.restore();
  x.save(); x.beginPath(); x.roundRect(px, py, w, h, 14); x.clip(); x.translate(px, py); draw(w, h, px, py); x.restore();
  x.fillStyle = '#64748b'; x.font = '600 13px sans-serif'; x.fillText(title, px + 14, py + h + 22);
};
x.fillStyle = '#0f172a'; x.font = 'bold 34px sans-serif'; x.fillText('OniJS · Canvas 2D', 40, 62);
x.fillStyle = '#64748b'; x.font = '16px sans-serif'; x.fillText('native software rasterizer, exact-area antialiasing, no browser', 40, 90);

card(40, 120, 290, 200, 'gradients', (w, h) => {
  let g = x.createLinearGradient(0, 0, w, 0); g.addColorStop(0, '#f97316'); g.addColorStop(.5, '#ec4899'); g.addColorStop(1, '#6366f1');
  x.fillStyle = g; x.fillRect(0, 0, w, 90);
  g = x.createRadialGradient(80, 145, 5, 80, 145, 50); g.addColorStop(0, '#fde68a'); g.addColorStop(1, '#f59e0b'); x.fillStyle = g; x.fillRect(0, 90, 160, 110);
  g = x.createConicGradient(0, 225, 145); for (let i = 0; i <= 6; i++) g.addColorStop(i / 6, `hsl(${i * 60},85%,55%)`); x.fillStyle = g; x.beginPath(); x.arc(225, 145, 45, 0, 7); x.fill();
});
card(350, 120, 290, 200, 'strokes: joins, caps, dashes', (w, h) => {
  x.lineWidth = 14; x.strokeStyle = '#0ea5e9';
  [['miter', 'butt'], ['round', 'round'], ['bevel', 'square']].forEach(([j, cap], i) => { x.lineJoin = j; x.lineCap = cap; x.beginPath(); x.moveTo(25 + i * 90, 85); x.lineTo(55 + i * 90, 30); x.lineTo(85 + i * 90, 85); x.stroke(); });
  x.strokeStyle = '#ef4444'; x.lineWidth = 3; x.lineCap = 'round'; x.setLineDash([2, 8]); x.beginPath(); x.moveTo(20, 120); x.bezierCurveTo(90, 60, 160, 180, 270, 110); x.stroke();
  x.setLineDash([14, 6]); x.strokeStyle = '#16a34a'; x.beginPath(); x.ellipse(145, 150, 110, 24, 0, 0, 7); x.stroke();
});
card(660, 120, 300, 200, 'transform + text', (w, h) => {
  x.fillStyle = '#7c3aed'; x.font = 'bold 30px sans-serif'; x.textAlign = 'center';
  for (let i = 0; i < 6; i++) { x.save(); x.translate(150, 100); x.rotate(i * Math.PI / 3); x.globalAlpha = .9 - i * .12; x.fillText('Oni', 55, 10); x.restore(); }
  x.globalAlpha = 1; x.textAlign = 'left'; x.fillStyle = '#334155'; x.font = 'italic 14px sans-serif'; x.fillText('rotated, alpha-faded glyph outlines', 40, 165);
});
card(40, 350, 290, 220, 'compositing', (w, h) => {
  x.fillStyle = '#fef3c7'; x.fillRect(0, 0, w, h);
  const ops = ['multiply', 'screen', 'difference', 'xor'];
  ops.forEach((op, i) => { const ox = 15 + (i % 2) * 135, oy = 15 + Math.floor(i / 2) * 95; x.globalCompositeOperation = 'source-over';
    x.fillStyle = '#ef4444'; x.beginPath(); x.arc(ox + 35, oy + 35, 30, 0, 7); x.fill();
    x.globalCompositeOperation = op; x.fillStyle = '#3b82f6'; x.beginPath(); x.arc(ox + 60, oy + 45, 30, 0, 7); x.fill();
    x.globalCompositeOperation = 'source-over'; x.fillStyle = '#334155'; x.font = '11px sans-serif'; x.fillText(op, ox + 30, oy + 88); });
});
card(350, 350, 290, 220, 'clip + pattern + shadow', (w, h) => {
  const t = new OffscreenCanvas(16, 16), tx = t.getContext('2d'); tx.fillStyle = '#e2e8f0'; tx.fillRect(0, 0, 16, 16); tx.fillStyle = '#94a3b8'; tx.fillRect(0, 0, 8, 8); tx.fillRect(8, 8, 8, 8);
  x.fillStyle = x.createPattern(t, 'repeat'); x.fillRect(0, 0, w, h);
  x.save(); x.beginPath(); for (let i = 0; i < 10; i++) { const a = i * Math.PI / 5 - Math.PI / 2, r = i % 2 ? 38 : 85; x[i ? 'lineTo' : 'moveTo'](145 + Math.cos(a) * r, 100 + Math.sin(a) * r); } x.closePath();
  x.shadowColor = 'rgba(0,0,0,.45)'; x.shadowBlur = 12; x.shadowOffsetX = 5; x.shadowOffsetY = 7; x.fillStyle = '#facc15'; x.fill(); x.shadowColor = 'transparent'; x.lineWidth = 4; x.strokeStyle = '#a16207'; x.lineJoin = 'round'; x.stroke(); x.restore();
});
card(660, 350, 300, 220, 'Path2D from SVG + ImageData', (w, h, px, py) => {
  x.save(); x.translate(20, 20); x.scale(1.4, 1.4); x.fillStyle = '#10b981'; x.fill(new Path2D('M10 80 C 40 10, 65 10, 95 80 S 150 150, 180 80 L 180 40 Z')); x.restore();
  const im = x.getImageData(px, py, w, h), d = im.data; for (let i = 0; i < d.length; i += 4) { if (i / 4 % w > w / 2 && d[i + 1] > d[i] + 40) { const g = d[i] * .3 + d[i + 1] * .59 + d[i + 2] * .11; d[i] = d[i + 1] = d[i + 2] = g; } } x.putImageData(im, px, py);
  x.fillStyle = '#334155'; x.font = '12px sans-serif'; x.fillText('right half: grayscale via getImageData', 14, 195);
});
c.save('/tmp/showcase.png');
console.log('wrote /tmp/showcase.png');
