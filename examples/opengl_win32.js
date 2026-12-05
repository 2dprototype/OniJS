// OpenGL 3.3+ embedded inside a Native Windows GUI (600x420)
import win32 from 'win32';
import gl from '../build/oni_gl.dll';
import { ImageData } from 'canvas';

if (!win32) {
  console.error('win32 library is only available on Windows.');
  process.exit(1);
}

win32.init();
const dark = win32.isDarkTheme();

const win = win32.createWindow({
  title: 'OniJS — OpenGL 3.3 inside Win32 UI',
  width: 600,
  height: 420,
  darkMode: dark,
  backdrop: 'mica',
});

// Left panel: native Win32 controls for the 3D scene
win32.createGroupBox(win, { text: 'OpenGL Controls', x: 12, y: 10, width: 200, height: 344 });

win32.createLabel(win, { text: 'Rotation Speed:', x: 24, y: 36, width: 170 });
const speedSlider = win32.createSlider(win, { x: 24, y: 58, width: 176, height: 28, min: 0, max: 100, value: 35 });

win32.createLabel(win, { text: 'Shader Mode:', x: 24, y: 98, width: 170 });
const modeCombo = win32.createComboBox(win, {
  x: 24, y: 120, width: 176,
  items: ['Lit Phong Cube', 'Normals RGB', 'Warm Sunset'],
  selectedIndex: 0,
});

const wireChk = win32.createCheckBox(win, { text: 'Wireframe (GL_LINE)', x: 24, y: 162, width: 176 });
const pauseChk = win32.createCheckBox(win, { text: 'Pause Rotation', x: 24, y: 192, width: 176 });
const resetBtn = win32.createButton(win, { text: 'Reset Angle', x: 24, y: 230, width: 176, height: 28 });

const infoLabel = win32.createLabel(win, { text: 'GL: Initializing...', x: 24, y: 274, width: 176, height: 64 });

// Right panel: embedded OpenGL 3.3+ viewport inside Win32 Canvas
const VW = 364, VH = 336;
const glView = win32.createCanvas(win, { x: 224, y: 18, width: VW, height: VH });
const ocv = glView.getCanvas();
const octx = ocv.getContext('2d');

const status = win32.createStatusBar(win, { text: 'OpenGL 3.3+ Ready' });
status.setParts([380, -1]);
status.setPartText(1, 'Win32 + oni_gl.dll');

// Initialize OpenGL 3.3+ offscreen FBO context
const glCtx = gl.createContext(VW, VH);
gl.makeCurrent(glCtx);
gl.enable(gl.DEPTH_TEST);
gl.enable(gl.CULL_FACE);

const glVer = gl.getString(gl.VERSION);
const glRen = gl.getString(gl.RENDERER);
infoLabel.setText(`GL: ${glVer.split(' ')[0]}\n${glRen.slice(0, 26)}`);

function compile(type, src) {
  const s = gl.createShader(type);
  gl.shaderSource(s, src);
  gl.compileShader(s);
  if (!gl.getShaderParameter(s, gl.COMPILE_STATUS)) throw new Error(gl.getShaderInfoLog(s));
  return s;
}
const vs = compile(gl.VERTEX_SHADER, `#version 330 core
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
}`);
const fs = compile(gl.FRAGMENT_SHADER, `#version 330 core
in vec3 vNormal;
in vec3 vColor;
uniform int uMode;
out vec4 FragColor;
void main() {
  vec3 N = normalize(vNormal);
  if (uMode == 1) {
    FragColor = vec4(N * 0.5 + 0.5, 1.0);
  } else if (uMode == 2) {
    vec3 L = normalize(vec3(0.6, 0.7, 0.5));
    float d = max(dot(N, L), 0.0);
    vec3 warm = mix(vec3(0.25, 0.08, 0.18), vec3(1.0, 0.58, 0.22), d);
    FragColor = vec4(warm, 1.0);
  } else {
    vec3 L = normalize(vec3(0.55, 0.8, 0.65));
    float d = max(dot(N, L), 0.0);
    FragColor = vec4(vColor * (0.28 + 0.72 * d), 1.0);
  }
}`);
const prog = gl.createProgram();
gl.attachShader(prog, vs); gl.attachShader(prog, fs);
gl.linkProgram(prog);
if (!gl.getProgramParameter(prog, gl.LINK_STATUS)) throw new Error(gl.getProgramInfoLog(prog));
gl.deleteShader(vs); gl.deleteShader(fs);

const faces = [
  [[0, 0, 1], [0.95, 0.35, 0.35], [-1,-1, 1,  1,-1, 1,  1, 1, 1, -1, 1, 1]],
  [[0, 0,-1], [0.30, 0.80, 0.55], [ 1,-1,-1, -1,-1,-1, -1, 1,-1,  1, 1,-1]],
  [[0, 1, 0], [0.35, 0.65, 0.98], [-1, 1, 1,  1, 1, 1,  1, 1,-1, -1, 1,-1]],
  [[0,-1, 0], [0.98, 0.78, 0.28], [-1,-1,-1,  1,-1,-1,  1,-1, 1, -1,-1, 1]],
  [[1, 0, 0], [0.78, 0.42, 0.95], [ 1,-1, 1,  1,-1,-1,  1, 1,-1,  1, 1, 1]],
  [[-1,0, 0], [0.25, 0.85, 0.90], [-1,-1,-1, -1,-1, 1, -1, 1, 1, -1, 1,-1]],
];
const verts = [], idx = [];
for (let f = 0; f < 6; f++) {
  const [n, c, p] = faces[f];
  const base = f * 4;
  for (let v = 0; v < 4; v++) verts.push(p[v*3], p[v*3+1], p[v*3+2], n[0], n[1], n[2], c[0], c[1], c[2]);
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
gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 3, gl.FLOAT, false, 36, 0);
gl.enableVertexAttribArray(1); gl.vertexAttribPointer(1, 3, gl.FLOAT, false, 36, 12);
gl.enableVertexAttribArray(2); gl.vertexAttribPointer(2, 3, gl.FLOAT, false, 36, 24);

const uMVP = gl.getUniformLocation(prog, 'uMVP');
const uModel = gl.getUniformLocation(prog, 'uModel');
const uMode = gl.getUniformLocation(prog, 'uMode');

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

const proj = perspective(Math.PI / 4, VW / VH, 0.1, 100.0);
let angle = 0;
let speed = 0.035;
let mode = 0;
let wireframe = false;
let paused = false;

function renderGL() {
  gl.makeCurrent(glCtx);
  gl.viewport(0, 0, VW, VH);
  gl.polygonMode(gl.FRONT_AND_BACK, wireframe ? gl.LINE : gl.FILL);
  gl.clearColor(0.07, 0.08, 0.13, 1.0);
  gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);

  const model = rotXY(angle * 0.7, angle, -4.3);
  const mvp = mul4(proj, model);

  gl.useProgram(prog);
  gl.uniformMatrix4fv(uMVP, false, mvp);
  gl.uniformMatrix4fv(uModel, false, model);
  gl.uniform1i(uMode, mode);
  gl.bindVertexArray(vao);
  gl.drawElements(gl.TRIANGLES, 36, gl.UNSIGNED_SHORT, 0);
  gl.finish();

  const rgba = gl.readPixelsRGBA(glCtx);
  octx.putImageData(new ImageData(new Uint8ClampedArray(rgba.buffer, rgba.byteOffset, rgba.byteLength), VW, VH), 0, 0);
  glView.invalidate(false);
}

speedSlider.on('change', (val) => {
  speed = (val / 100) * 0.1;
  status.setPartText(0, `Speed: ${(speed * 60).toFixed(1)} rad/s`);
});
modeCombo.on('change', () => {
  mode = modeCombo.getSelectedIndex();
  status.setPartText(0, `Shader mode: ${['Lit Phong', 'Normals RGB', 'Warm Sunset'][mode]}`);
});
wireChk.on('change', () => {
  wireframe = wireChk.getChecked();
  status.setPartText(0, `Polygon mode: ${wireframe ? 'GL_LINE' : 'GL_FILL'}`);
});
pauseChk.on('change', () => { paused = pauseChk.getChecked(); });
resetBtn.on('click', () => { angle = 0; renderGL(); });

win.setTimer(1, 16);
win.on('timer', (id) => {
  if (id === 1) {
    if (!paused) angle += speed;
    renderGL();
  }
});
win.on('resize', () => status.setBounds(0, 0, 0, 0));
win.on('close', () => {
  gl.destroyContext(glCtx);
  win32.quit(0);
});

renderGL();
