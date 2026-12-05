import gl from '/build/oni_gl.dll';
import { ImageData, OffscreenCanvas } from 'canvas';

let passed = 0, failed = 0;
function test(name, fn) {
  try { fn(); passed++; }
  catch (e) { failed++; console.error('FAIL', name + ':', e.message || e); }
}
function ok(v, msg) { if (!v) throw new Error(msg || 'assertion failed'); }
function eq(a, b, msg) { if (a !== b) throw new Error(msg || `${a} !== ${b}`); }

test('create offscreen OpenGL 3.3 context and query version', () => {
  const ctx = gl.createContext(128, 128);
  ok(ctx > 0, 'context handle > 0');
  const ver = gl.getString(gl.VERSION);
  const ren = gl.getString(gl.RENDERER);
  ok(ver.length > 0, 'GL_VERSION non-empty: ' + ver);
  ok(ren.length > 0, 'GL_RENDERER non-empty: ' + ren);
  eq(gl.getError(), gl.NO_ERROR, 'no initial GL error');
  gl.destroyContext(ctx);
});

test('shader + VAO + VBO triangle + readPixelsRGBA + Canvas ImageData', () => {
  const W = 64, H = 64;
  const ctx = gl.createContext(W, H);
  gl.makeCurrent(ctx);

  const vsSrc = `#version 330 core
layout (location = 0) in vec2 aPos;
void main() { gl_Position = vec4(aPos, 0.0, 1.0); }`;
  const fsSrc = `#version 330 core
out vec4 FragColor;
uniform vec4 uColor;
void main() { FragColor = uColor; }`;

  const vs = gl.createShader(gl.VERTEX_SHADER);
  gl.shaderSource(vs, vsSrc);
  gl.compileShader(vs);
  eq(gl.getShaderParameter(vs, gl.COMPILE_STATUS), 1, gl.getShaderInfoLog(vs));

  const fs = gl.createShader(gl.FRAGMENT_SHADER);
  gl.shaderSource(fs, fsSrc);
  gl.compileShader(fs);
  eq(gl.getShaderParameter(fs, gl.COMPILE_STATUS), 1, gl.getShaderInfoLog(fs));

  const prog = gl.createProgram();
  gl.attachShader(prog, vs);
  gl.attachShader(prog, fs);
  gl.linkProgram(prog);
  eq(gl.getProgramParameter(prog, gl.LINK_STATUS), 1, gl.getProgramInfoLog(prog));
  gl.deleteShader(vs);
  gl.deleteShader(fs);

  const vao = gl.createVertexArray();
  const vbo = gl.createBuffer();
  gl.bindVertexArray(vao);
  gl.bindBuffer(gl.ARRAY_BUFFER, vbo);
  gl.bufferData(gl.ARRAY_BUFFER, new Float32Array([
    -1, -1,  1, -1,  1,  1,
    -1, -1,  1,  1, -1,  1,
  ]), gl.STATIC_DRAW);
  gl.enableVertexAttribArray(0);
  gl.vertexAttribPointer(0, 2, gl.FLOAT, false, 8, 0);

  gl.viewport(0, 0, W, H);
  gl.clearColor(0.0, 0.0, 0.0, 1.0);
  gl.clear(gl.COLOR_BUFFER_BIT);
  gl.useProgram(prog);
  gl.uniform4f(gl.getUniformLocation(prog, 'uColor'), 0.2, 0.8, 0.4, 1.0);
  gl.drawArrays(gl.TRIANGLES, 0, 6);
  gl.finish();
  eq(gl.getError(), gl.NO_ERROR, 'no GL error after draw');

  const rgba = gl.readPixelsRGBA(ctx);
  eq(rgba.length, W * H * 4, 'RGBA byte length');
  const mid = ((H >> 1) * W + (W >> 1)) * 4;
  ok(rgba[mid] >= 45 && rgba[mid] <= 56, 'red ~51, got ' + rgba[mid]);
  ok(rgba[mid + 1] >= 198 && rgba[mid + 1] <= 210, 'green ~204, got ' + rgba[mid + 1]);
  ok(rgba[mid + 2] >= 96 && rgba[mid + 2] <= 108, 'blue ~102, got ' + rgba[mid + 2]);
  eq(rgba[mid + 3], 255, 'alpha 255');

  // Render into OffscreenCanvas via ImageData
  const canvas = new OffscreenCanvas(W, H);
  const c2d = canvas.getContext('2d');
  const img = new ImageData(new Uint8ClampedArray(rgba.buffer, rgba.byteOffset, rgba.byteLength), W, H);
  c2d.putImageData(img, 0, 0);
  const out = c2d.getImageData(W >> 1, H >> 1, 1, 1).data;
  ok(out[1] >= 198 && out[1] <= 210, 'canvas pixel green matches');

  gl.deleteBuffer(vbo);
  gl.deleteVertexArray(vao);
  gl.deleteProgram(prog);
  gl.destroyContext(ctx);
});

test('textures + custom framebuffer + resizeContext', () => {
  const ctx = gl.createContext(32, 32);
  gl.makeCurrent(ctx);

  const tex = gl.createTexture();
  gl.bindTexture(gl.TEXTURE_2D, tex);
  const texData = new Uint8Array([255, 0, 0, 255,  0, 255, 0, 255,  0, 0, 255, 255,  255, 255, 0, 255]);
  gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA8, 2, 2, 0, gl.RGBA, gl.UNSIGNED_BYTE, texData);
  gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.NEAREST);
  gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.NEAREST);

  const fbo = gl.createFramebuffer();
  gl.bindFramebuffer(gl.FRAMEBUFFER, fbo);
  gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, tex, 0);
  eq(gl.checkFramebufferStatus(gl.FRAMEBUFFER), gl.FRAMEBUFFER_COMPLETE, 'FBO complete');

  gl.resizeContext(ctx, 64, 48);
  const px = gl.readPixelsRGBA(ctx);
  eq(px.length, 64 * 48 * 4, 'resized RGBA size');

  gl.deleteFramebuffer(fbo);
  gl.deleteTexture(tex);
  gl.destroyContext(ctx);
});

console.log(`gl_test: ${passed} passed, ${failed} failed`);
if (failed > 0) throw new Error(`${failed} test(s) failed`);
