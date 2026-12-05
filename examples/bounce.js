// Animated balls: requestAnimationFrame + mouse/keyboard events (works unchanged in a browser, too).
const ctx = canvas.getContext('2d');
const balls = Array.from({ length: 60 }, (_, i) => ({
  x: Math.random() * canvas.width, y: Math.random() * canvas.height,
  vx: (Math.random() - 0.5) * 300, vy: (Math.random() - 0.5) * 300,
  r: 8 + Math.random() * 18, hue: (i * 37) % 360,
}));
let mouse = { x: canvas.width / 2, y: canvas.height / 2 }, paused = false, last = 0, fps = 0;

canvas.addEventListener('mousemove', (e) => { mouse = { x: e.offsetX, y: e.offsetY }; });
canvas.addEventListener('mousedown', (e) => {
  balls.push({ x: e.offsetX, y: e.offsetY, vx: (Math.random() - 0.5) * 400, vy: -200, r: 14, hue: Math.random() * 360 });
});
window.addEventListener('keydown', (e) => { if (e.key === ' ') paused = !paused; if (e.key === 'Escape') process.exit(0); });

function frame(t) {
  const dt = Math.min((t - last) / 1000, 0.05); last = t; fps = fps * 0.9 + (1 / Math.max(dt, 1e-3)) * 0.1;
  const { width: W, height: H } = canvas;
  const g = ctx.createLinearGradient(0, 0, 0, H); g.addColorStop(0, '#0f172a'); g.addColorStop(1, '#1e293b');
  ctx.fillStyle = g; ctx.fillRect(0, 0, W, H);
  for (const b of balls) {
    if (!paused) {
      const dx = mouse.x - b.x, dy = mouse.y - b.y, d = Math.hypot(dx, dy) + 1;
      b.vx += (dx / d) * 60 * dt; b.vy += (dy / d) * 60 * dt + 300 * dt;
      b.x += b.vx * dt; b.y += b.vy * dt;
      if (b.x < b.r) { b.x = b.r; b.vx *= -0.9; } if (b.x > W - b.r) { b.x = W - b.r; b.vx *= -0.9; }
      if (b.y < b.r) { b.y = b.r; b.vy *= -0.9; } if (b.y > H - b.r) { b.y = H - b.r; b.vy *= -0.85; }
    }
    const rg = ctx.createRadialGradient(b.x - b.r / 3, b.y - b.r / 3, b.r / 8, b.x, b.y, b.r);
    rg.addColorStop(0, `hsl(${b.hue}, 90%, 75%)`); rg.addColorStop(1, `hsl(${b.hue}, 80%, 40%)`);
    ctx.fillStyle = rg; ctx.beginPath(); ctx.arc(b.x, b.y, b.r, 0, Math.PI * 2); ctx.fill();
  }
  ctx.fillStyle = '#e2e8f0'; ctx.font = '14px sans-serif'; ctx.textBaseline = 'top';
  ctx.fillText(`${balls.length} balls  ${fps.toFixed(0)} fps   click: add   space: pause   esc: quit`, 12, 10);
  requestAnimationFrame(frame);
}
requestAnimationFrame(frame);
