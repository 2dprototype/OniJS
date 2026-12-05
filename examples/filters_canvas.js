// Canvas 2D filters, wordSpacing, small-caps, and high-quality scaling (600x420)
import { canvas, OffscreenCanvas } from 'canvas';
import oni from 'oni';

const W = 600, H = 420;
canvas.width = W;
canvas.height = H;
oni.setSize(W, H);
oni.setTitle('OniJS — Canvas 2D Filters & Text');

const ctx = canvas.getContext('2d');

// Create a small 8x8 checkerboard offscreen source to test bicubic scaling
const src = new OffscreenCanvas(8, 8);
const sctx = src.getContext('2d');
for (let y = 0; y < 8; y++) {
  for (let x = 0; x < 8; x++) {
    sctx.fillStyle = (x + y) % 2 === 0 ? '#e76f51' : '#2a9d8f';
    sctx.fillRect(x, y, 1, 1);
  }
}

let t = 0;
function draw() {
  t += 0.025;
  ctx.save();
  ctx.fillStyle = '#141824';
  ctx.fillRect(0, 0, W, H);

  // Header with small-caps and wordSpacing
  ctx.fillStyle = '#f4f1de';
  ctx.font = 'bold 24px sans-serif';
  ctx.fontVariantCaps = 'small-caps';
  ctx.wordSpacing = '8px';
  ctx.fillText('OniJS Canvas 2D Filters', 24, 42);
  ctx.restore();

  const cards = [
    { label: 'blur(3px)', filter: 'blur(3px)' },
    { label: 'hue-rotate + saturate', filter: `hue-rotate(${(t * 90) % 360}deg) saturate(180%)` },
    { label: 'drop-shadow', filter: 'drop-shadow(6px 6px 6px rgba(0,0,0,0.85))' },
    { label: 'grayscale + contrast', filter: 'grayscale(100%) contrast(160%)' },
    { label: 'invert(100%)', filter: 'invert(100%)' },
    { label: 'sepia + brightness', filter: 'sepia(90%) brightness(115%)' },
  ];

  for (let i = 0; i < cards.length; i++) {
    const col = i % 3;
    const row = Math.floor(i / 3);
    const x = 24 + col * 188;
    const y = 72 + row * 165;

    ctx.fillStyle = '#1f2638';
    ctx.beginPath();
    ctx.roundRect(x, y, 174, 148, 12);
    ctx.fill();

    ctx.save();
    ctx.filter = cards[i].filter;
    ctx.imageSmoothingEnabled = true;
    ctx.imageSmoothingQuality = 'high';
    ctx.drawImage(src, x + 22, y + 18, 130, 86);
    ctx.restore();

    ctx.fillStyle = '#cbd5e1';
    ctx.font = '13px sans-serif';
    ctx.textAlign = 'center';
    ctx.fillText(cards[i].label, x + 87, y + 130);
    ctx.textAlign = 'left';
  }

  requestAnimationFrame(draw);
}
requestAnimationFrame(draw);
