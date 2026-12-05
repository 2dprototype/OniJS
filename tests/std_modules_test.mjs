import win32, { createWindow } from 'win32';
import sdl from 'sdl';
import { Image, OffscreenCanvas, Path2D, loadImage } from 'canvas';
import fs from 'fs';
import { readFile, writeFile, rm } from 'fs/promises';
import os from 'os';
import path from 'path';
import http from 'http';
import oni from 'oni';
import * as lib from '/tests/lib.mjs';

const assert = {
  ok(v, msg) { if (!v) throw new Error(msg || 'assertion failed'); },
  equal(a, b, msg) { if (a !== b) throw new Error(msg || `${a} !== ${b}`); },
};

let passed = 0, failed = 0;
async function test(name, fn) {
  try { await fn(); passed++; }
  catch (e) { failed++; console.error('FAIL', name + ':', e.message || e); }
}

await test('strict imports: no non-standard globals', async () => {
  for (const k of ['win32', 'sdl', 'fs', 'os', 'path', 'http', 'https', 'net', 'dgram', 'dns', 'socket', 'ws']) {
    assert.equal(globalThis[k], undefined, `globalThis.${k} should be undefined`);
  }
  assert.equal(typeof createWindow, 'function');
  assert.equal(typeof win32.createWindow, 'function');
  assert.equal(typeof sdl.getVersion, 'function');
  assert.equal(typeof oni.readFile, 'function');
  assert.equal(typeof lib.eq, 'function');
});

await test('fs & fs/promises & path', async () => {
  const dir = path.join(os.tmpdir(), 'onijs_fs_test_' + Date.now());
  fs.mkdirSync(dir, { recursive: true });
  const fp = path.join(dir, 'hello.txt');
  fs.writeFileSync(fp, 'hello');
  fs.appendFileSync(fp, ' world');
  assert.equal(fs.existsSync(fp), true);
  assert.equal(fs.readFileSync(fp, 'utf8'), 'hello world');
  const st = fs.statSync(fp);
  assert.equal(st.isFile(), true);
  assert.equal(st.size, 11);
  assert.ok(fs.readdirSync(dir).includes('hello.txt'));

  const fp2 = path.join(dir, 'copy.txt');
  fs.copyFileSync(fp, fp2);
  await writeFile(fp2, 'async-data');
  assert.equal(await readFile(fp2, 'utf8'), 'async-data');

  const fd = fs.openSync(fp, 'r');
  const buf = new Uint8Array(5);
  assert.equal(fs.readSync(fd, buf, 0, 5), 5);
  fs.closeSync(fd);
  assert.equal(new TextDecoder().decode(buf), 'hello');

  await rm(dir, { recursive: true, force: true });
  assert.equal(fs.existsSync(dir), false);
});

await test('os module completeness', async () => {
  assert.ok(os.hostname().length > 0);
  assert.ok(os.homedir().length > 0);
  assert.ok(os.tmpdir().length > 0);
  assert.ok(Array.isArray(os.cpus()) && os.cpus().length >= 1);
  assert.ok(os.totalmem() > 0 && os.freemem() > 0);
  assert.ok(os.uptime() >= 0);
  assert.ok(os.userInfo().username.length > 0);
  assert.ok(Object.keys(os.networkInterfaces()).length > 0);
  assert.ok(os.EOL === '\r\n' || os.EOL === '\n');
});

await test('Image() from data URL and HTTP server', async () => {
  const c = new OffscreenCanvas(16, 16);
  const ctx = c.getContext('2d');
  ctx.fillStyle = '#00ff00';
  ctx.fillRect(0, 0, 16, 16);
  const pngBytes = new Uint8Array(c.toBuffer('image/png'));

  const srv = http.createServer((req, res) => {
    res.writeHead(200, { 'Content-Type': 'image/png' });
    res.end(pngBytes);
  });
  srv.listen(0, '127.0.0.1');
  const port = srv.address().port;

  const img = await loadImage(`http://127.0.0.1:${port}/test.png`);
  assert.equal(img.complete, true);
  assert.equal(img.naturalWidth, 16);
  assert.equal(img.naturalHeight, 16);
  srv.close();
});

console.log(`std_modules_test: ${passed} passed, ${failed} failed`);
if (failed) process.exit(1);
