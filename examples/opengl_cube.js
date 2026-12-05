import gl from '../build/oni_gl.dll';
import { canvas, ImageData } from 'canvas';
import oni from 'oni';

const W = 600, H = 420;
canvas.width = W;
canvas.height = H;
oni.setSize(W, H);
oni.setTitle('OniJS — OpenGL 3.3+ Cube');
const ctx2d = canvas.getContext('2d');

const glCtx = gl.createContext(W, H);
gl.makeCurrent(glCtx);
gl.enable(gl.DEPTH_TEST);
gl.enable(gl.CULL_FACE);

const vsSrc = `#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec3 aColor;
uniform mat4 uMVP;
uniform mat4 uModel;
out vec3 vNormal;
out vec3 vColor;
void main() {
  gl_Position = uMVP * vec4(aPos, 1.0);
  vNormal = mat3(uModel) * aNormal;
  vColor = aColor;
}`;

const fsSrc = `#version 330 core
in vec3 vNormal;
in vec3 vColor;
out vec4 FragColor;
void main() {
  vec3 N = normalize(vNormal);
  vec3 L = normalize(vec3(0.55, 0.8, 0.65));
  float diff = max(dot(N, L), 0.0);
  vec3 col = vColor * (0.28 + 0.72 * diff);
  FragColor = vec4(col, 1.0);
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

// Cube vertices: x, y, z, nx, ny, nz, r, g, b
const faces = [
  [[0, 0, 1], [0.95, 0.35, 0.35], [-1,-1, 1,  1,-1, 1,  1, 1, 1, -1, 1, 1]],
  [[0, 0,-1], [0.30, 0.80, 0.55], [ 1,-1,-1, -1,-1,-1, -1, 1,-1,  1, 1,-1]],
  [[0, 1, 0], [0.35, 0.65, 0.98], [-1, 1, 1,  1, 1, 1,  1, 1,-1, -1, 1,-1]],
  [[0,-1, 0], [0.98, 0.78, 0.28], [-1,-1,-1,  1,-1,-1,  1,-1, 1, -1,-1, 1]],
  [[1, 0, 0], [0.78, 0.42, 0.95], [ 1,-1, 1,  1,-1,-1,  1, 1,-1,  1, 1, 1]],
  [[-1,0, 0], [0.25, 0.85, 0.90], [-1,-1,-1, -1,-1, 1, -1, 1, 1, -1, 1,-1]],
];
const verts = [];
const idx = [];
for (let f = 0; f < 6; f++) {
  const [n, c, p] = faces[f];
  const base = f * 4;
  for (let v = 0; v < 4; v++) {
    verts.push(p[v*3], p[v*3+1], p[v*3+2], n[0], n[1], n[2], c[0], c[1], c[2]);
  }
  idx.push(base, base+1, base+2, base, base+2, base+3);
}

const vao = gl.createVertexArray();
const vbo = gl.createBuffer();
const ebo = gl.createBuffer();
gl.bindVertexArray(vao);
gl.bindBuffer(gl.ARRAY_BUFFER, vbo);
gl.bufferData(gl.ARRAY_BUFFER, new Float32Array(verts), gl.STATIC_DRAW);
gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, ebo);
gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, new Uint16Array(idx), gl.STATIC_DRAW);
const stride = 9 * 4;
gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 3, gl.FLOAT, false, stride, 0);
gl.enableVertexAttribArray(1); gl.vertexAttribPointer(1, 3, gl.FLOAT, false, stride, 3 * 4);
gl.enableVertexAttribArray(2); gl.vertexAttribPointer(2, 3, gl.FLOAT, false, stride, 6 * 4);

const uMVP = gl.getUniformLocation(prog, 'uMVP');
const uModel = gl.getUniformLocation(prog, 'uModel');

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
  return new Float32Array([
    cy, sx*sy, -cx*sy, 0,
    0, cx, sx, 0,
    sy, -sx*cy, cx*cy, 0,
    0, 0, tz, 1
  ]);
}

const proj = perspective(Math.PI / 4, W / H, 0.1, 100.0);
const glVersion = gl.getString(gl.VERSION);
let angle = 0;

function frame() {
  angle += 0.025;
  gl.makeCurrent(glCtx);
  gl.viewport(0, 0, W, H);
  gl.clearColor(0.07, 0.08, 0.12, 1.0);
  gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);

  const model = rotXY(angle * 0.7, angle, -4.2);
  const mvp = mul4(proj, model);

  gl.useProgram(prog);
  gl.uniformMatrix4fv(uMVP, false, mvp);
  gl.uniformMatrix4fv(uModel, false, model);
  gl.bindVertexArray(vao);
  gl.drawElements(gl.TRIANGLES, 36, gl.UNSIGNED_SHORT, 0);
  gl.finish();

  const rgba = gl.readPixelsRGBA(glCtx);
  const img = new ImageData(new Uint8ClampedArray(rgba.buffer, rgba.byteOffset, rgba.byteLength), W, H);
  ctx2d.putImageData(img, 0, 0);

  ctx2d.fillStyle = 'rgba(255,255,255,0.88)';
  ctx2d.font = '14px sans-serif';
  ctx2d.fillText(`OniJS OpenGL 3.3 Plugin (${glVersion})`, 16, 28);

  requestAnimationFrame(frame);
}

requestAnimationFrame(frame);
