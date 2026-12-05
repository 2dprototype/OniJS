import gl from '../build/oni_gl.dll';
import { canvas, ImageData } from 'canvas';
import oni from 'oni';

const W = 600, H = 420;
canvas.width = W;
canvas.height = H;
oni.setSize(W, H);
oni.setTitle('OniJS — OpenGL 3.3 Instanced 3D Wave (1,000 Cubes)');
const ctx2d = canvas.getContext('2d');

const glCtx = gl.createContext(W, H);
gl.makeCurrent(glCtx);
gl.enable(gl.DEPTH_TEST);
gl.enable(gl.CULL_FACE);

const vsSrc = `#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec3 aOffset;
layout (location = 3) in vec3 aColor;
uniform mat4 uVP;
uniform float uTime;
out vec3 vNormal;
out vec3 vColor;
void main() {
  float wave = sin(aOffset.x * 0.65 + uTime * 2.2) * cos(aOffset.z * 0.65 + uTime * 1.8) * 1.15;
  vec3 worldPos = aPos * 0.32 + vec3(aOffset.x, aOffset.y + wave, aOffset.z);
  gl_Position = uVP * vec4(worldPos, 1.0);
  vNormal = aNormal;
  vColor = aColor;
}`;

const fsSrc = `#version 330 core
in vec3 vNormal;
in vec3 vColor;
out vec4 FragColor;
void main() {
  vec3 N = normalize(vNormal);
  vec3 L = normalize(vec3(0.4, 0.9, 0.5));
  float diff = max(dot(N, L), 0.0);
  FragColor = vec4(vColor * (0.25 + 0.75 * diff), 1.0);
}`;

function compile(type, src) {
  const s = gl.createShader(type);
  gl.shaderSource(s, src);
  gl.compileShader(s);
  if (!gl.getShaderParameter(s, gl.COMPILE_STATUS)) throw new Error(gl.getShaderInfoLog(s));
  return s;
}
const vs = compile(gl.VERTEX_SHADER, vsSrc);
const fs = compile(gl.FRAGMENT_SHADER, fsSrc);
const prog = gl.createProgram();
gl.attachShader(prog, vs);
gl.attachShader(prog, fs);
gl.linkProgram(prog);
if (!gl.getProgramParameter(prog, gl.LINK_STATUS)) throw new Error(gl.getProgramInfoLog(prog));
gl.deleteShader(vs);
gl.deleteShader(fs);

const faces = [
  [[0, 0, 1], [-1,-1, 1,  1,-1, 1,  1, 1, 1, -1,-1, 1,  1, 1, 1, -1, 1, 1]],
  [[0, 0,-1], [ 1,-1,-1, -1,-1,-1, -1, 1,-1,  1,-1,-1, -1, 1,-1,  1, 1,-1]],
  [[0, 1, 0], [-1, 1, 1,  1, 1, 1,  1, 1,-1, -1, 1, 1,  1, 1,-1, -1, 1,-1]],
  [[0,-1, 0], [-1,-1,-1,  1,-1,-1,  1,-1, 1, -1,-1,-1,  1,-1, 1, -1,-1, 1]],
  [[1, 0, 0], [ 1,-1, 1,  1,-1,-1,  1, 1,-1,  1,-1, 1,  1, 1,-1,  1, 1, 1]],
  [[-1,0, 0], [-1,-1,-1, -1,-1, 1, -1, 1, 1, -1,-1,-1, -1, 1, 1, -1, 1,-1]],
];
const cubeVerts = [];
for (const [n, p] of faces) {
  for (let i = 0; i < 6; i++) cubeVerts.push(p[i*3], p[i*3+1], p[i*3+2], n[0], n[1], n[2]);
}

const GRID = 10;
const COUNT = GRID * GRID * GRID;
const instData = new Float32Array(COUNT * 6);
let k = 0;
for (let x = 0; x < GRID; x++) {
  for (let y = 0; y < GRID; y++) {
    for (let z = 0; z < GRID; z++) {
      instData[k++] = (x - (GRID - 1) / 2) * 0.9;
      instData[k++] = (y - (GRID - 1) / 2) * 0.9;
      instData[k++] = (z - (GRID - 1) / 2) * 0.9;
      instData[k++] = 0.2 + 0.8 * (x / (GRID - 1));
      instData[k++] = 0.25 + 0.7 * (y / (GRID - 1));
      instData[k++] = 0.35 + 0.65 * (z / (GRID - 1));
    }
  }
}

const vao = gl.createVertexArray();
const vbo = gl.createBuffer();
const ivbo = gl.createBuffer();
gl.bindVertexArray(vao);

gl.bindBuffer(gl.ARRAY_BUFFER, vbo);
gl.bufferData(gl.ARRAY_BUFFER, new Float32Array(cubeVerts), gl.STATIC_DRAW);
gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 3, gl.FLOAT, false, 24, 0);
gl.enableVertexAttribArray(1); gl.vertexAttribPointer(1, 3, gl.FLOAT, false, 24, 12);

gl.bindBuffer(gl.ARRAY_BUFFER, ivbo);
gl.bufferData(gl.ARRAY_BUFFER, instData, gl.STATIC_DRAW);
gl.enableVertexAttribArray(2); gl.vertexAttribPointer(2, 3, gl.FLOAT, false, 24, 0);
gl.vertexAttribDivisor(2, 1);
gl.enableVertexAttribArray(3); gl.vertexAttribPointer(3, 3, gl.FLOAT, false, 24, 12);
gl.vertexAttribDivisor(3, 1);

function mul4(a, b) {
  const o = new Float32Array(16);
  for (let c = 0; c < 4; c++)
    for (let r = 0; r < 4; r++)
      o[c*4+r] = a[r]*b[c*4] + a[4+r]*b[c*4+1] + a[8+r]*b[c*4+2] + a[12+r]*b[c*4+3];
  return o;
}
function perspective(fov, aspect, near, far) {
  const f = 1 / Math.tan(fov / 2), nf = 1 / (near - far);
  return new Float32Array([f/aspect,0,0,0, 0,f,0,0, 0,0,(far+near)*nf,-1, 0,0,2*far*near*nf,0]);
}
function rotXY(ax, ay, tz) {
  const cx = Math.cos(ax), sx = Math.sin(ax), cy = Math.cos(ay), sy = Math.sin(ay);
  return new Float32Array([cy, sx*sy, -cx*sy, 0, 0, cx, sx, 0, sy, -sx*cy, cx*cy, 0, 0, 0, tz, 1]);
}

const proj = perspective(Math.PI / 4, W / H, 0.1, 100.0);
const uVP = gl.getUniformLocation(prog, 'uVP');
const uTime = gl.getUniformLocation(prog, 'uTime');
let t = 0;

function frame() {
  t += 0.02;
  gl.makeCurrent(glCtx);
  gl.viewport(0, 0, W, H);
  gl.clearColor(0.05, 0.06, 0.10, 1.0);
  gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);

  const vp = mul4(proj, rotXY(0.45, t * 0.5, -16.5));
  gl.useProgram(prog);
  gl.uniformMatrix4fv(uVP, false, vp);
  gl.uniform1f(uTime, t);
  gl.bindVertexArray(vao);
  gl.drawArraysInstanced(gl.TRIANGLES, 0, 36, COUNT);
  gl.finish();

  const rgba = gl.readPixelsRGBA(glCtx);
  ctx2d.putImageData(new ImageData(new Uint8ClampedArray(rgba.buffer, rgba.byteOffset, rgba.byteLength), W, H), 0, 0);
  ctx2d.fillStyle = 'rgba(255,255,255,0.9)';
  ctx2d.font = '13px sans-serif';
  ctx2d.fillText(`Instanced 3D Wave: ${COUNT} cubes (drawArraysInstanced)`, 14, 24);

  requestAnimationFrame(frame);
}

requestAnimationFrame(frame);
