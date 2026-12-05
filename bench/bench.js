// OniJS canvas micro-benchmarks. usage: oni --headless bench/bench.js
const W = 1280, H = 720;
const c = new OffscreenCanvas(W, H), x = c.getContext('2d');
const rnd = (() => { let s = 12345; return () => (s = (s * 1664525 + 1013904223) >>> 0) / 4294967296; })();
function bench(name, n, fn) {
  fn(Math.min(n, 20)); // warmup
  const t = performance.now(); fn(n); const ms = performance.now() - t;
  console.log(`${name.padEnd(34)} ${ms.toFixed(1).padStart(8)} ms   ${(n / ms * 1000).toFixed(0).padStart(9)} ops/s   ${(ms / n * 1000).toFixed(1).padStart(8)} us/op`);
}
x.fillStyle = '#fff'; x.fillRect(0, 0, W, H);
bench('fillRect 50x50 (opaque)', 20000, (n) => { for (let i = 0; i < n; i++) { x.fillStyle = '#e63946'; x.fillRect(rnd() * W, rnd() * H, 50, 50); } });
bench('fillRect 50x50 (alpha .5)', 20000, (n) => { x.fillStyle = 'rgba(0,100,200,.5)'; for (let i = 0; i < n; i++) x.fillRect(rnd() * W, rnd() * H, 50, 50); });
bench('fillRect full-screen opaque', 200, (n) => { x.fillStyle = '#123456'; for (let i = 0; i < n; i++) x.fillRect(0, 0, W, H); });
bench('fillRect full-screen alpha', 100, (n) => { x.fillStyle = 'rgba(255,255,255,0.1)'; for (let i = 0; i < n; i++) x.fillRect(0, 0, W, H); });
bench('clearRect full-screen', 500, (n) => { for (let i = 0; i < n; i++) x.clearRect(0, 0, W, H); });
bench('arc fill r=20', 20000, (n) => { x.fillStyle = '#2a9d8f'; for (let i = 0; i < n; i++) { x.beginPath(); x.arc(rnd() * W, rnd() * H, 20, 0, 6.2832); x.fill(); } });
bench('arc fill r=100', 3000, (n) => { x.fillStyle = '#2a9d8f'; for (let i = 0; i < n; i++) { x.beginPath(); x.arc(rnd() * W, rnd() * H, 100, 0, 6.2832); x.fill(); } });
bench('line stroke w=2 (200px)', 20000, (n) => { x.strokeStyle = '#000'; x.lineWidth = 2; for (let i = 0; i < n; i++) { x.beginPath(); x.moveTo(rnd() * W, rnd() * H); x.lineTo(rnd() * W, rnd() * H); x.stroke(); } });
bench('polyline 100 pts stroke round', 2000, (n) => { x.lineJoin = 'round'; x.lineCap = 'round'; x.lineWidth = 3; for (let i = 0; i < n; i++) { x.beginPath(); x.moveTo(0, H / 2); for (let k = 1; k <= 100; k++) x.lineTo(k * 12, H / 2 + Math.sin(k + i) * 100); x.stroke(); } });
bench('bezier stroke dashed', 3000, (n) => { x.setLineDash([8, 4]); for (let i = 0; i < n; i++) { x.beginPath(); x.moveTo(rnd() * W, rnd() * H); x.bezierCurveTo(rnd() * W, rnd() * H, rnd() * W, rnd() * H, rnd() * W, rnd() * H); x.stroke(); } x.setLineDash([]); });
bench('roundRect fill 100x60', 10000, (n) => { x.fillStyle = '#457b9d'; for (let i = 0; i < n; i++) { x.beginPath(); x.roundRect(rnd() * W, rnd() * H, 100, 60, 12); x.fill(); } });
bench('linear gradient fill 300x300', 500, (n) => { const g = x.createLinearGradient(0, 0, 300, 300); g.addColorStop(0, 'red'); g.addColorStop(1, 'blue'); x.fillStyle = g; for (let i = 0; i < n; i++) x.fillRect(0, 0, 300, 300); });
bench('radial gradient fill 300x300', 300, (n) => { const g = x.createRadialGradient(150, 150, 10, 150, 150, 150); g.addColorStop(0, 'yellow'); g.addColorStop(1, 'purple'); x.fillStyle = g; for (let i = 0; i < n; i++) x.fillRect(0, 0, 300, 300); });
bench('fillText 20 chars 16px', 5000, (n) => { x.font = '16px sans-serif'; x.fillStyle = '#000'; for (let i = 0; i < n; i++) x.fillText('The quick brown fox!!', rnd() * W, rnd() * H); });
bench('measureText', 50000, (n) => { for (let i = 0; i < n; i++) x.measureText('The quick brown fox!!'); });
const sp = new OffscreenCanvas(64, 64), sx = sp.getContext('2d'); sx.fillStyle = 'orange'; sx.beginPath(); sx.arc(32, 32, 30, 0, 6.2832); sx.fill();
bench('drawImage 64x64 (int pos)', 20000, (n) => { for (let i = 0; i < n; i++) x.drawImage(sp, (rnd() * W) | 0, (rnd() * H) | 0); });
bench('drawImage 64x64 (frac pos, bilinear)', 10000, (n) => { for (let i = 0; i < n; i++) x.drawImage(sp, rnd() * W, rnd() * H); });
bench('drawImage scaled 128x128', 5000, (n) => { for (let i = 0; i < n; i++) x.drawImage(sp, rnd() * W, rnd() * H, 128, 128); });
bench('drawImage rotated', 5000, (n) => { for (let i = 0; i < n; i++) { x.save(); x.translate(rnd() * W, rnd() * H); x.rotate(rnd() * 6); x.drawImage(sp, -32, -32); x.restore(); } });
bench('clip circle + fillRect', 3000, (n) => { for (let i = 0; i < n; i++) { x.save(); x.beginPath(); x.arc(640, 360, 200, 0, 6.2832); x.clip(); x.fillStyle = '#f4a261'; x.fillRect(400, 160, 480, 400); x.restore(); } });
bench('shadowBlur=10 rect', 500, (n) => { x.shadowColor = 'rgba(0,0,0,.5)'; x.shadowBlur = 10; x.fillStyle = '#fff'; for (let i = 0; i < n; i++) x.fillRect(rnd() * W, rnd() * H, 80, 80); x.shadowColor = 'transparent'; x.shadowBlur = 0; });
bench('getImageData 256x256', 500, (n) => { for (let i = 0; i < n; i++) x.getImageData(0, 0, 256, 256); });
bench('putImageData 256x256', 500, (n) => { const d = x.getImageData(0, 0, 256, 256); for (let i = 0; i < n; i++) x.putImageData(d, 100, 100); });
bench('1000 small rects / "frame"', 60, (n) => { for (let f = 0; f < n; f++) { x.clearRect(0, 0, W, H); for (let i = 0; i < 1000; i++) { x.fillStyle = i & 1 ? '#e76f51' : '#264653'; x.fillRect(rnd() * W, rnd() * H, 20, 20); } } });
bench('500 circles / "frame"', 60, (n) => { for (let f = 0; f < n; f++) { x.clearRect(0, 0, W, H); x.fillStyle = '#e9c46a'; for (let i = 0; i < 500; i++) { x.beginPath(); x.arc(rnd() * W, rnd() * H, 12, 0, 6.2832); x.fill(); } } });
