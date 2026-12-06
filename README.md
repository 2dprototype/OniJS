# OniJS

**A small JavaScript runtime for graphics, tools and native GUIs.** Think Node/Bun, but with a built-in, browser-compatible
**Canvas 2D** instead of a DOM: `oni app.js` gives your script a global `canvas` and the APIs you already know from the browser,
plus the system access of a server runtime (files, sockets, HTTP/TLS, native libraries) and optional native Windows/SDL3 windows.

```js
// hello.js  ->  oni hello.js
const ctx = canvas.getContext('2d');
ctx.fillStyle = '#264653'; ctx.fillRect(0, 0, canvas.width, canvas.height);
ctx.fillStyle = 'white'; ctx.font = 'bold 64px sans-serif'; ctx.textAlign = 'center';
ctx.fillText('OniJS', canvas.width / 2, canvas.height / 2);
```

![showcase](docs/showcase.png)

## What it is for
* **Run existing HTML5 canvas code** (games, generative art, charts, demos) outside a browser, in a window or **headless**.
* **Render images on a server / CI**: `oni --headless --screenshot out.png chart.js`, with no GPU, display or browser.
* **Lightweight desktop tools and games**: single ~2 MB executable, pure-CPU rendering, idle windows cost ~0 CPU. Built for weak hardware.
* **Scripted system glue**: `fs`, `os`, `path`, `fetch`, `http(s)` servers, WebSocket, TCP/UDP, DNS, raw sockets.
* **Native Windows GUIs** from JS (`win32`: windows, Common Controls, menus, tray, dialogs, Mica/dark mode) and **direct SDL3** access (`sdl`).
* **Call native code**: `ffi.dlopen` any shared library, write C/C++ plugins against a stable header, or use the bundled OpenGL 3.3+ plugin.

## What's inside
| Layer | Implementation |
|---|---|
| JavaScript engine | [QuickJS-ng](https://github.com/quickjs-ng/quickjs) 0.18 (ES2023+, modules, async, BigInt) |
| 2D engine | own C rasterizer: exact-area analytic antialiasing, stroker, 26 composite modes, gradients, patterns, shadows, filters, text via stb_truetype |
| Web compat layer | `src/js/bootstrap.js` (timers, events, `Image`, `fetch`, `document`/`window` shims, ...) embedded in the binary |
| Networking | Mongoose + mbedTLS (TLS 1.2/1.3, embedded CA bundle) + raw sockets |
| Window / input | SDL3 (optional) or headless null platform; native Win32 GUI module on Windows |
| Native interop | `ffi` module + header-only plugin SDK (`include/oni_plugin.h`) + `plugins/oni_gl.c` |

## Build
**Windows** (vendored SDL3 + mbedTLS + Mongoose):
```bat
build.bat            :: Release build -> build\oni.exe + build\SDL3.dll
build.bat headless   :: no SDL (ONI_SDL=OFF)
build.bat clean
```
**Linux / macOS**:
```sh
make                                      # headless-capable ./oni
make SDL=1 SDL3_PREFIX=/path/to/sdl3      # with SDL3 window
make DEBUG=1                              # ASan + UBSan
make test
```
CMake also works: `cmake -S . -B build -G Ninja -DONI_SDL=ON`.

## Usage
```
oni [options] <script.js|script.mjs> [args...]
  --headless  --size WxH  --title TEXT  --frames N  --fps N  --screenshot FILE  --no-throttle  -v  -h
```
Scripts run as classic scripts by default; `.mjs` files or files with `import`/`export` run as ES modules.
Built-in modules: `canvas`, `oni`, `fs`, `fs/promises`, `os`, `path`, `http`, `https`, `ws`, `net`, `dgram`, `dns`, `socket`,
`sdl`, `win32`, `ffi` — importable with or without a `node:` prefix. Native plugins load with `import x from './plugin.dll'`.

## Documentation
Everything is in [`docs/`](docs/README.md):
[CLI](docs/cli.md) · [globals](docs/globals.md) · [`oni`](docs/oni.md) · [Canvas 2D](docs/canvas.md) · [fs/os/path](docs/fs-os-path.md) ·
[networking](docs/networking.md) · [SDL3](docs/sdl.md) · [Win32 GUI](docs/win32.md) · [FFI & plugins](docs/ffi-plugins.md) ·
[OpenGL](docs/opengl.md) · [QuickJS language reference](docs/quickjs.md)

## Examples (`examples/`)
`hello.js`, `bounce.js`, `showcase.js` (Canvas 2D), `filters_canvas.js`, `window_control.js`, `image_http.js`, `fs_os_path.js`,
`net_http_ws.js`, `net_tcp_udp.js`, `sdl_native.js`, `win32_gui.js`, `win32_advanced.js`, `cpp_native.js`, `opengl_*.js`.

## Project layout
```
src/main.c               CLI
src/runtime.c            QuickJS runtime, module loader, event loop, timers, rAF, present
src/js_canvas.c          Canvas bindings         src/image_io.c   image decode/encode (stb)
src/js_fs_os.c  src/js_net.c  src/js_ffi.c  src/js_sdl.c  src/js_win32.c    native modules
src/canvas/              path, stroke, raster, paint, font, context  (the 2D engine, no JS/window)
src/platform/            platform_sdl.c / platform_null.c
src/js/bootstrap.js      JS compatibility layer (embedded)
include/oni_plugin.h     native plugin SDK        plugins/oni_gl.c  OpenGL plugin
tools/embed.c            embeds fonts/bootstrap/CA bundle into the binary
third_party/             quickjs, stb, mongoose, mbedtls, sdl3 (headers/dll), certs
tests/ bench/ examples/  tests, benchmarks, demos
```

## Status & limits
* Complex text shaping (Arabic, Bengali, Devanagari, ligatures, bidi) is not implemented; Latin and other simple scripts work.
* No DOM tree, WebGL or WebAudio (OpenGL via plugin, audio via `sdl`).
* `win32` is Windows-only; `oni_gl` is WGL (Windows) only.
* QuickJS is an interpreter: keep hot loops short or push them into native code.

## Tests & benchmarks
`make test` runs the suites in `tests/` (API conformance, robustness, std modules, networking, FFI, GL, Win32). `oni --headless bench/bench.js` measures rendering speed on your device.

## Licenses
OniJS' own code: see the repository license. Bundled third-party components and their licenses: [THIRD_PARTY.md](THIRD_PARTY.md).
