import gl from '../build/oni_gl.dll';
import { canvas, ImageData } from 'canvas';
import oni from 'oni';

const W = 600, H = 420;
canvas.width = W;
canvas.height = H;
oni.setSize(W, H);
oni.setTitle('OniJS — OpenGL 3.3 FBO Texture + Post-Process');
const ctx2d = canvas.getContext('2d');

const glCtx = gl.createContext(W, H);
gl.makeCurrent(glCtx);

function compile(type, src) {
  const s = gl.createShader(type);
  gl.shaderSource(s, src);
  gl.compileShader(s);
  if (!gl.getShaderParameter(s, gl.COMPILE_STATUS)) throw new Error(gl.getShaderInfoLog(s));
  return s;
}
function makeProgram(vsSrc, fsSrc) {
  const vs = compile(gl.VERTEX_SHADER, vsSrc);
  const fs = compile(gl.FRAGMENT_SHADER, fsSrc);
  const p = gl.createProgram();
  gl.attachShader(p, vs); gl.attachShader(p, fs);
  gl.linkProgram(p);
  if (!gl.getProgramParameter(p, gl.LINK_STATUS)) throw new Error(gl.getProgramInfoLog(p));
  gl.deleteShader(vs); gl.deleteShader(fs);
  return p;
}

// Pass 1: Textured rotating quad into custom FBO
const sceneProg = makeProgram(
  `#version 330 core
  layout (location = 0) in vec2 aPos;
  layout (location = 1) in vec2 aUV;
  uniform float uAngle;
  uniform float uAspect;
  out vec2 vUV;
  void main() {
    float c = cos(uAngle), s = sin(uAngle);
    vec2 p = vec2(aPos.x * c - aPos.y * s, aPos.x * s + aPos.y * c) * 0.65;
    p.x /= uAspect;
    gl_Position = vec4(p, 0.0, 1.0);
    vUV = aUV;
  }`,
  `#version 330 core
  in vec2 vUV;
  out vec4 FragColor;
  uniform sampler2D uTex;
  void main() {
    FragColor = texture(uTex, vUV);
  }`
);

// Pass 2: Fullscreen post-processing (chromatic aberration + vignette + scanlines)
const postProg = makeProgram(
  `#version 330 core
  layout (location = 0) in vec2 aPos;
  layout (location = 1) in vec2 aUV;
  out vec2 vUV;
  void main() {
    gl_Position = vec4(aPos, 0.0, 1.0);
    vUV = aUV;
  }`,
  `#version 330 core
  in vec2 vUV;
  out vec4 FragColor;
  uniform sampler2D uScreen;
  uniform float uTime;
  void main() {
    vec2 d = vUV - 0.5;
    float shift = 0.008 * sin(uTime * 2.0);
    float r = texture(uScreen, vUV + vec2(shift, 0.0)).r;
    float g = texture(uScreen, vUV).g;
    float b = texture(uScreen, vUV - vec2(shift, 0.0)).b;
    vec3 col = vec3(r, g, b);
    col *= 0.88 + 0.12 * sin(vUV.y * 280.0 + uTime * 8.0);
    col *= 1.0 - dot(d, d) * 0.9;
    FragColor = vec4(col, 1.0);
  }`
);

// Procedural 64x64 checkerboard texture
const TS = 64;
const texPixels = new Uint8Array(TS * TS * 4);
for (let y = 0; y < TS; y++) {
  for (let x = 0; x < TS; x++) {
    const i = (y * TS + x) * 4;
    const chk = ((x >> 3) + (y >> 3)) & 1;
    texPixels[i]   = chk ? 245 : 38;
    texPixels[i+1] = chk ? 110 : 185;
    texPixels[i+2] = chk ? 65  : 220;
    texPixels[i+3] = 255;
  }
}
const checkerTex = gl.createTexture();
gl.bindTexture(gl.TEXTURE_2D, checkerTex);
gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA8, TS, TS, 0, gl.RGBA, gl.UNSIGNED_BYTE, texPixels);
gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.NEAREST);
gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.NEAREST);

// Custom FBO
const fboTex = gl.createTexture();
gl.bindTexture(gl.TEXTURE_2D, fboTex);
gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA8, W, H, 0, gl.RGBA, gl.UNSIGNED_BYTE, null);
gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR);
gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.LINEAR);
gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);

const fbo = gl.createFramebuffer();
gl.bindFramebuffer(gl.FRAMEBUFFER, fbo);
gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, fboTex, 0);
if (gl.checkFramebufferStatus(gl.FRAMEBUFFER) !== gl.FRAMEBUFFER_COMPLETE) {
  throw new Error('Custom FBO incomplete');
}

const vao = gl.createVertexArray();
const vbo = gl.createBuffer();
gl.bindVertexArray(vao);
gl.bindBuffer(gl.ARRAY_BUFFER, vbo);
gl.bufferData(gl.ARRAY_BUFFER, new Float32Array([
  -1,-1, 0,0,  1,-1, 1,0,  1, 1, 1,1,
  -1,-1, 0,0,  1, 1, 1,1, -1, 1, 0,1
]), gl.STATIC_DRAW);
gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 2, gl.FLOAT, false, 16, 0);
gl.enableVertexAttribArray(1); gl.vertexAttribPointer(1, 2, gl.FLOAT, false, 16, 8);

const uAngle = gl.getUniformLocation(sceneProg, 'uAngle');
const uAspect = gl.getUniformLocation(sceneProg, 'uAspect');
const uTime = gl.getUniformLocation(postProg, 'uTime');
let t = 0;

function frame() {
  t += 0.025;
  gl.makeCurrent(glCtx);

  // Pass 1: render into custom FBO
  gl.bindFramebuffer(gl.FRAMEBUFFER, fbo);
  gl.viewport(0, 0, W, H);
  gl.clearColor(0.08, 0.09, 0.14, 1.0);
  gl.clear(gl.COLOR_BUFFER_BIT);
  gl.useProgram(sceneProg);
  gl.uniform1f(uAngle, t);
  gl.uniform1f(uAspect, W / H);
  gl.activeTexture(gl.TEXTURE0);
  gl.bindTexture(gl.TEXTURE_2D, checkerTex);
  gl.bindVertexArray(vao);
  gl.drawArrays(gl.TRIANGLES, 0, 6);

  // Pass 2: restore default offscreen context FBO and apply post-process
  gl.makeCurrent(glCtx);
  gl.viewport(0, 0, W, H);
  gl.useProgram(postProg);
  gl.uniform1f(uTime, t);
  gl.activeTexture(gl.TEXTURE0);
  gl.bindTexture(gl.TEXTURE_2D, fboTex);
  gl.bindVertexArray(vao);
  gl.drawArrays(gl.TRIANGLES, 0, 6);
  gl.finish();

  const rgba = gl.readPixelsRGBA(glCtx);
  ctx2d.putImageData(new ImageData(new Uint8ClampedArray(rgba.buffer, rgba.byteOffset, rgba.byteLength), W, H), 0, 0);
  ctx2d.fillStyle = 'rgba(255,255,255,0.9)';
  ctx2d.font = '13px sans-serif';
  ctx2d.fillText('2-Pass FBO Render-to-Texture + Post-Processing', 14, 24);

  requestAnimationFrame(frame);
}

requestAnimationFrame(frame);
