// Advanced OpenGL 3.3+ Triangle + Live ASCII Art Converter in Win32 UI (600x420)
import win32 from 'win32';
import gl from '../build/oni_gl.dll';
import oni from 'oni';
import { ImageData } from 'canvas';

if (!win32) {
  console.error('win32 library is only available on Windows.');
  process.exit(1);
}

win32.init();
const dark = win32.isDarkTheme();

const win = win32.createWindow({
  title: 'OniJS — OpenGL Triangle + Live ASCII Art',
  width: 600,
  height: 420,
  darkMode: dark,
  backdrop: 'mica',
});

// Top-left: OpenGL 3.3+ Viewport
const VW = 276, VH = 250;
win32.createGroupBox(win, { text: 'OpenGL 3.3+ Shader Triangle', x: 10, y: 8, width: VW + 12, height: VH + 28 });
const glView = win32.createCanvas(win, { x: 16, y: 28, width: VW, height: VH });
const glOcv = glView.getCanvas();
const glOctx = glOcv.getContext('2d');

// Top-right: Live Colored ASCII Art Viewport
const AW = 286, AH = 250;
win32.createGroupBox(win, { text: 'Live Framebuffer ASCII Art', x: 304, y: 8, width: AW + 12, height: AH + 28 });
const asciiView = win32.createCanvas(win, { x: 310, y: 28, width: AW, height: AH });
const asciiOcv = asciiView.getCanvas();
const asciiOctx = asciiOcv.getContext('2d');

// Bottom: Win32 Native Controls
win32.createGroupBox(win, { text: 'Shader & ASCII Controls', x: 10, y: 292, width: 580, height: 64 });
win32.createLabel(win, { text: 'Effect:', x: 22, y: 318, width: 45 });
const modeCombo = win32.createComboBox(win, {
  x: 68, y: 314, width: 135,
  items: ['Neon Barycentric', 'Plasma Wave', 'Hologram Rings'],
  selectedIndex: 0,
});

win32.createLabel(win, { text: 'Speed:', x: 212, y: 318, width: 45 });
const speedSlider = win32.createSlider(win, { x: 256, y: 312, width: 100, height: 26, min: 0, max: 100, value: 40 });

const wireChk = win32.createCheckBox(win, { text: 'Wire', x: 364, y: 316, width: 55 });
const colorChk = win32.createCheckBox(win, { text: 'Color ASCII', x: 422, y: 316, width: 90 });
colorChk.setChecked(true);
const copyBtn = win32.createButton(win, { text: 'Copy', x: 518, y: 313, width: 60, height: 26 });

const status = win32.createStatusBar(win, { text: 'Rendering OpenGL 3.3+ -> ASCII Art' });
status.setParts([380, -1]);
status.setPartText(1, 'Win32 + GLSL 3.30');

// OpenGL 3.3+ Setup
const glCtx = gl.createContext(VW, VH);
gl.makeCurrent(glCtx);
gl.enable(gl.BLEND);
gl.blendFunc(gl.SRC_ALPHA, gl.ONE_MINUS_SRC_ALPHA);

function compile(type, src) {
  const s = gl.createShader(type);
  gl.shaderSource(s, src);
  gl.compileShader(s);
  if (!gl.getShaderParameter(s, gl.COMPILE_STATUS)) throw new Error(gl.getShaderInfoLog(s));
  return s;
}

const vs = compile(gl.VERTEX_SHADER, `#version 330 core
layout (location = 0) in vec2 aPos;
layout (location = 1) in vec3 aBary;
layout (location = 2) in vec3 aColor;
uniform float uAngle;
uniform float uAspect;
out vec3 vBary;
out vec3 vColor;
out vec2 vPos;
void main() {
  float c = cos(uAngle), s = sin(uAngle);
  float tilt = 0.28 * sin(uAngle * 1.7);
  vec2 p = vec2(aPos.x * c - aPos.y * s, aPos.x * s + aPos.y * c);
  float z = 1.0 + p.y * tilt;
  p = (p / z) * 0.85;
  p.x /= uAspect;
  gl_Position = vec4(p, 0.0, 1.0);
  vBary = aBary;
  vColor = aColor;
  vPos = aPos;
}`);

const fs = compile(gl.FRAGMENT_SHADER, `#version 330 core
in vec3 vBary;
in vec3 vColor;
in vec2 vPos;
uniform float uTime;
uniform int uMode;
out vec4 FragColor;

void main() {
  float edge = min(min(vBary.x, vBary.y), vBary.z);
  float border = 1.0 - smoothstep(0.0, 0.045, edge);
  vec3 col = vColor;

  if (uMode == 0) {
    float pulse = 0.5 + 0.5 * sin(length(vPos) * 14.0 - uTime * 4.0);
    col = mix(vColor, vec3(1.0), border * 0.85) * (0.65 + 0.45 * pulse);
  } else if (uMode == 1) {
    float p = sin(vPos.x * 10.0 + uTime * 3.0) + sin(vPos.y * 10.0 - uTime * 2.5)
            + sin((vPos.x + vPos.y) * 8.0 + uTime * 2.0);
    col = 0.5 + 0.5 * cos(p + vec3(0.0, 2.1, 4.2));
    col = mix(col, vec3(1.0), border * 0.7);
  } else {
    float ring = sin(edge * 55.0 - uTime * 5.0);
    float mask = smoothstep(0.2, 0.8, ring * 0.5 + 0.5);
    col = mix(vec3(0.05, 0.75, 0.95), vec3(0.95, 0.25, 0.85), mask);
    col += vec3(0.6) * border;
  }
  FragColor = vec4(clamp(col, 0.0, 1.0), 1.0);
}`);

const prog = gl.createProgram();
gl.attachShader(prog, vs); gl.attachShader(prog, fs);
gl.linkProgram(prog);
if (!gl.getProgramParameter(prog, gl.LINK_STATUS)) throw new Error(gl.getProgramInfoLog(prog));
gl.deleteShader(vs); gl.deleteShader(fs);

// Equilateral triangle: x, y, bary(3), color(3)
const triVerts = new Float32Array([
   0.000,  0.90,  1, 0, 0,  1.0, 0.22, 0.38,
  -0.780, -0.45,  0, 1, 0,  0.18, 0.92, 0.58,
   0.780, -0.45,  0, 0, 1,  0.25, 0.60, 1.00,
]);

const vao = gl.createVertexArray();
const vbo = gl.createBuffer();
gl.bindVertexArray(vao);
gl.bindBuffer(gl.ARRAY_BUFFER, vbo);
gl.bufferData(gl.ARRAY_BUFFER, triVerts, gl.STATIC_DRAW);
gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 2, gl.FLOAT, false, 32, 0);
gl.enableVertexAttribArray(1); gl.vertexAttribPointer(1, 3, gl.FLOAT, false, 32, 8);
gl.enableVertexAttribArray(2); gl.vertexAttribPointer(2, 3, gl.FLOAT, false, 32, 20);

const uAngle = gl.getUniformLocation(prog, 'uAngle');
const uAspect = gl.getUniformLocation(prog, 'uAspect');
const uTime = gl.getUniformLocation(prog, 'uTime');
const uMode = gl.getUniformLocation(prog, 'uMode');

const RAMP = ' .:-=+*#%@';
const COLS = 44, ROWS = 24;
let angle = 0, speed = 0.035, mode = 0, wireframe = false, colorAscii = true;
let lastAsciiText = '';

function renderFrame() {
  gl.makeCurrent(glCtx);
  gl.viewport(0, 0, VW, VH);
  gl.polygonMode(gl.FRONT_AND_BACK, wireframe ? gl.LINE : gl.FILL);
  gl.clearColor(0.04, 0.05, 0.08, 1.0);
  gl.clear(gl.COLOR_BUFFER_BIT);

  gl.useProgram(prog);
  gl.uniform1f(uAngle, angle);
  gl.uniform1f(uAspect, VW / VH);
  gl.uniform1f(uTime, angle * 1.5);
  gl.uniform1i(uMode, mode);
  gl.bindVertexArray(vao);
  gl.drawArrays(gl.TRIANGLES, 0, 3);
  gl.finish();

  const rgba = gl.readPixelsRGBA(glCtx);
  glOctx.putImageData(new ImageData(new Uint8ClampedArray(rgba.buffer, rgba.byteOffset, rgba.byteLength), VW, VH), 0, 0);
  glView.invalidate(false);

  // Convert OpenGL RGBA framebuffer -> Live ASCII Art
  asciiOctx.fillStyle = '#090b10';
  asciiOctx.fillRect(0, 0, AW, AH);
  asciiOctx.font = 'bold 10px Consolas, monospace';
  asciiOctx.textBaseline = 'top';

  const cellW = AW / COLS;
  const cellH = AH / ROWS;
  let plainLines = [];

  for (let r = 0; r < ROWS; r++) {
    const sy = Math.min(VH - 1, Math.floor(((r + 0.5) / ROWS) * VH));
    let line = '';
    for (let c = 0; c < COLS; c++) {
      const sx = Math.min(VW - 1, Math.floor(((c + 0.5) / COLS) * VW));
      const p = (sy * VW + sx) * 4;
      const R = rgba[p], G = rgba[p + 1], B = rgba[p + 2];
      const lum = (0.299 * R + 0.587 * G + 0.114 * B) / 255;
      const ch = RAMP[Math.min(RAMP.length - 1, Math.floor(lum * RAMP.length))];
      line += ch;
      if (ch !== ' ') {
        asciiOctx.fillStyle = colorAscii ? `rgb(${R},${G},${B})` : '#4ade80';
        asciiOctx.fillText(ch, 4 + c * cellW, 4 + r * cellH);
      }
    }
    plainLines.push(line);
  }
  lastAsciiText = plainLines.join('\n');
  asciiView.invalidate(false);
}

modeCombo.on('change', () => { mode = modeCombo.getSelectedIndex(); });
speedSlider.on('change', (v) => { speed = (v / 100) * 0.09; });
wireChk.on('change', () => { wireframe = wireChk.getChecked(); });
colorChk.on('change', () => { colorAscii = colorChk.getChecked(); });
copyBtn.on('click', () => {
  oni.setClipboard(lastAsciiText);
  status.setPartText(0, 'Copied ASCII frame (' + COLS + 'x' + ROWS + ') to clipboard!');
});

win.setTimer(1, 16);
win.on('timer', (id) => {
  if (id === 1) {
    angle += speed;
    renderFrame();
  }
});
win.on('close', () => {
  gl.destroyContext(glCtx);
  win32.quit(0);
});

renderFrame();
