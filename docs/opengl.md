# OpenGL plugin (`plugins/oni_gl.c`, Windows)

A WGL-based OpenGL 3.3+ binding built as a native plugin. It renders to an offscreen context; you read pixels back
(`readPixelsRGBA`) into the Canvas for display, or draw directly into a native window (`createWindowContext`).

Build (MinGW): `gcc -shared -O2 -Iinclude plugins/oni_gl.c -o build/oni_gl.dll -lopengl32 -lgdi32`
(Mesa software GL can be dropped next to the exe: `third_party/mesa/opengl32.dll`, see `CMakeLists.txt`.)

```js
import gl from './build/oni_gl.dll';
const c = gl.createContext(600, 420); gl.makeCurrent(c);
gl.enable(gl.DEPTH_TEST);
// ... shaders, buffers, draw ...
const rgba = gl.readPixelsRGBA(c, 600, 420);   // bytes → ImageData → ctx2d.putImageData
```
Examples: `examples/opengl_triangle_ascii.js`, `opengl_cube.js`, `opengl_instanced.js`, `opengl_framebuffer.js`, `opengl_shader_art.js`, `opengl_win32.js`.

## Functions
**Context**: `createContext(w,h) createWindowContext(hwnd) makeCurrent resizeContext(ctx,w,h) swapBuffers swapInterval readPixelsRGBA(ctx,w,h) destroyContext`
**Shaders/programs**: `createShader shaderSource compileShader getShaderParameter getShaderInfoLog deleteShader createProgram attachShader linkProgram getProgramParameter getProgramInfoLog useProgram deleteProgram`
**Uniforms/attributes**: `getUniformLocation uniform1i uniform1f uniform2f uniform3f uniform4f uniformMatrix3fv uniformMatrix4fv getAttribLocation bindAttribLocation`
**Buffers/VAOs**: `createVertexArray bindVertexArray deleteVertexArray createBuffer bindBuffer bufferData bufferSubData deleteBuffer enableVertexAttribArray disableVertexAttribArray vertexAttribPointer vertexAttribIPointer vertexAttribDivisor`
**Draw/state**: `clearColor clearDepth clear viewport scissor drawArrays drawElements drawArraysInstanced drawElementsInstanced enable disable depthFunc depthMask blendFunc blendFuncSeparate blendEquation cullFace frontFace polygonMode lineWidth pixelStorei finish flush getError getString getInteger`
**Textures**: `createTexture bindTexture activeTexture texImage2D texSubImage2D texParameteri texParameterf generateMipmap deleteTexture`
**Framebuffers**: `createFramebuffer bindFramebuffer framebufferTexture2D framebufferRenderbuffer checkFramebufferStatus deleteFramebuffer createRenderbuffer bindRenderbuffer renderbufferStorage deleteRenderbuffer blitFramebuffer`
**Constants**: exported as properties with their standard GL names minus the prefix (e.g. `gl.DEPTH_TEST`, `gl.TRIANGLES`, `gl.FLOAT`, `gl.VERTEX_SHADER`).
Semantics follow desktop OpenGL (not WebGL): integer handles, typed arrays for data.
