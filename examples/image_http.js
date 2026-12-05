// Web-standard Image() loading from HTTP + Canvas 2D rendering (600x420)
import { canvas, OffscreenCanvas, Image } from 'canvas';
import oni from 'oni';
import http from 'http';

const W = 600, H = 420;
canvas.width = W;
canvas.height = H;
oni.setSize(W, H);
oni.setTitle('OniJS — Image() over HTTP (600x420)');

const ctx = canvas.getContext('2d');

// Generate a PNG sprite in memory and serve it over local HTTP
const sprite = new OffscreenCanvas(96, 96);
const sctx = sprite.getContext('2d');
sctx.fillStyle = '#38bdf8';
sctx.beginPath();
sctx.arc(48, 48, 44, 0, Math.PI * 2);
sctx.fill();
sctx.fillStyle = '#0f172a';
sctx.font = 'bold 20px sans-serif';
sctx.textAlign = 'center';
sctx.textBaseline = 'middle';
sctx.fillText('OniJS', 48, 48);
const pngBytes = new Uint8Array(sprite.toBuffer('image/png'));

const srv = http.createServer((req, res) => {
  res.writeHead(200, { 'Content-Type': 'image/png' });
  res.end(pngBytes);
});
srv.listen(0, '127.0.0.1');
const port = srv.address().port;

const img = new Image();
img.onload = () => {
  ctx.fillStyle = '#0f172a';
  ctx.fillRect(0, 0, W, H);
  ctx.drawImage(img, W / 2 - img.width / 2, H / 2 - img.height / 2);
  ctx.fillStyle = '#e2e8f0';
  ctx.font = '14px sans-serif';
  ctx.textAlign = 'center';
  ctx.fillText(`Loaded ${img.naturalWidth}x${img.naturalHeight} PNG via new Image() from http://127.0.0.1:${port}`, W / 2, H - 32);
  srv.close();
};
img.src = `http://127.0.0.1:${port}/sprite.png`;
