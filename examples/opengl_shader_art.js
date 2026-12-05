import gl from '../build/oni_gl.dll';
import { canvas, ImageData } from 'canvas';
import oni from 'oni';

const W = 600, H = 420;
canvas.width = W;
canvas.height = H;
oni.setSize(W, H);
oni.setTitle('OniJS — OpenGL 3.3 GLSL Shader Art');
const ctx2d = canvas.getContext('2d');

const glCtx = gl.createContext(W, H);
gl.makeCurrent(glCtx);

const vsSrc = `#version 330 core
layout (location = 0) in vec2 aPos;
out vec2 vUV;
void main() {
  vUV = aPos * 0.5 + 0.5;
  gl_Position = vec4(aPos, 0.0, 1.0);
}`;

const fsSrc = `#version 330 core
in vec2 vUV;
out vec4 FragColor;
uniform float uTime;
uniform vec2 uRes;

vec3 palette(float t) {
  vec3 a = vec3(0.5, 0.5, 0.5);
  vec3 b = vec3(0.5, 0.5, 0.5);
  vec3 c = vec3(1.0, 1.0, 1.0);
  vec3 d = vec3(0.263, 0.416, 0.557);
  return a + b * cos(6.28318 * (c * t + d));
}

void main() {
  vec2 uv = (gl_FragCoord.xy * 2.0 - uRes) / uRes.y;
  vec2 uv0 = uv;
  vec3 finalColor = vec3(0.0);

  for (float i = 0.0; i < 4.0; i++) {
    uv = fract(uv * 1.5) - 0.5;
    float d = length(uv) * exp(-length(uv0));
    vec3 col = palette(length(uv0) + i * 0.4 + uTime * 0.4);
    d = sin(d * 8.0 + uTime) / 8.0;
    d = abs(d);
    d = pow(0.012 / max(d, 0.001), 1.2);
    finalColor += col * d;
  }
  FragColor = vec4(clamp(finalColor, 0.0, 1.0), 1.0);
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

const vao = gl.createVertexArray();
const vbo = gl.createBuffer();
gl.bindVertexArray(vao);
gl.bindBuffer(gl.ARRAY_BUFFER, vbo);
gl.bufferData(gl.ARRAY_BUFFER, new Float32Array([-1,-1, 1,-1, 1,1, -1,-1, 1,1, -1,1]), gl.STATIC_DRAW);
gl.enableVertexAttribArray(0);
gl.vertexAttribPointer(0, 2, gl.FLOAT, false, 8, 0);

const uTime = gl.getUniformLocation(prog, 'uTime');
const uRes = gl.getUniformLocation(prog, 'uRes');
let t = 0;

function frame() {
  t += 0.025;
  gl.makeCurrent(glCtx);
  gl.viewport(0, 0, W, H);
  gl.useProgram(prog);
  gl.uniform1f(uTime, t);
  gl.uniform2f(uRes, W, H);
  gl.bindVertexArray(vao);
  gl.drawArrays(gl.TRIANGLES, 0, 6);
  gl.finish();

  const rgba = gl.readPixelsRGBA(glCtx);
  ctx2d.putImageData(new ImageData(new Uint8ClampedArray(rgba.buffer, rgba.byteOffset, rgba.byteLength), W, H), 0, 0);
  ctx2d.fillStyle = 'rgba(0,0,0,0.45)';
  ctx2d.fillRect(10, 10, 265, 28);
  ctx2d.fillStyle = '#fff';
  ctx2d.font = '13px sans-serif';
  ctx2d.fillText('GLSL 3.30 Core — Fractal Neon', 20, 29);

  requestAnimationFrame(frame);
}

requestAnimationFrame(frame);
