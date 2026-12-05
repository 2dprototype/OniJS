# OniJS

A small JavaScript runtime (think Node/Bun, but for graphics) with a **native, browser-compatible Canvas 2D API**.
Run `oni app.js` and your script gets a global `canvas` that behaves like an HTML `<canvas>`:
`getContext('2d')`, `requestAnimationFrame`, `Path2D`, `OffscreenCanvas`, `ImageData`, mouse/keyboard events, and so on.
Existing browser canvas code should run unchanged.

* **Engine:** C (≈4.5k lines, plus ≈0.5k lines of JS compat layer) — own 2D rasterizer, QuickJS-ng for JavaScript, SDL3 for the window.
* **Footprint:** 2.3 MB single binary (includes a default font), no other runtime dependencies.
* **Built for weak hardware:** pure CPU rendering with exact-area antialiasing, dirty-rect presenting, and render-on-demand (an idle window uses ~0 CPU).

```js
// hello.js  ->  oni hello.js
const ctx = canvas.getContext('2d');
ctx.fillStyle = '#264653'; ctx.fillRect(0, 0, canvas.width, canvas.height);
ctx.fillStyle = 'white'; ctx.font = 'bold 64px sans-serif'; ctx.textAlign = 'center';
ctx.fillText('OniJS', canvas.width / 2, canvas.height / 2);
```

![showcase](docs/showcase.png)
*`examples/showcase.js`, rendered headless by OniJS itself.*

## Build

### Windows (one command, vendored SDL3 + mbedTLS + Mongoose)
```bat
build.bat                 :: incremental Release build -> build\oni.exe + build\SDL3.dll
build.bat headless        :: headless-only build (ONI_SDL=OFF)
build.bat clean           :: remove build\
```

### Linux / macOS
```sh
make                      # headless-capable binary -> ./oni
make SDL=1 SDL3_PREFIX=/path/to/sdl3-install     # with SDL3 window
make DEBUG=1              # ASan + UBSan build
make test                 # run the test suite
```
CMake is also provided (`cmake -S . -B build -G Ninja -DONI_SDL=ON`).

## Documentation & Examples
- Full API Reference: [`docs/API.md`](docs/API.md)
- Examples in `examples/`:
  - `examples/showcase.js` — Canvas 2D showcase
  - `examples/filters_canvas.js` — Canvas 2D CSS filters, `wordSpacing`, `small-caps`, bicubic scaling (`600x420`)
  - `examples/window_control.js` — SDL3 window controls (`600x420`)
  - `examples/sdl_native.js` — Pure `sdl.*` native SDL3 renderer (`600x420`)
  - `examples/win32_gui.js` & `examples/win32_advanced.js` — Native Windows GUI (`win32.*`, `600x420`)
  - `examples/net_http_ws.js` & `examples/net_tcp_udp.js` — HTTP/HTTPS, `fetch`, WebSockets, TCP, UDP, DNS

## Usage

```
oni [options] script.js|script.mjs [args...]
  --headless          no window: render offscreen (servers, tests, CI)
  --size WxH          size of the global `canvas` (default 800x600)
  --title TEXT        window title
  --frames N          exit after N animation frames
  --screenshot FILE   save the global `canvas` as PNG on exit
  --no-throttle       don't pace requestAnimationFrame (benchmarks)
```

Scripts are classic scripts by default (globals, `this === globalThis`, like a `<script>` tag). A file is treated as an
ES module when it ends in `.mjs` or has an `import`/`export` statement at the start of a line. Relative and absolute
imports of `.js/.mjs/.json` work; `import.meta.url/dirname/filename` are set.

Other globals: `console`, `setTimeout/Interval/Immediate`, `queueMicrotask`, `performance`, `process` (argv, exit, exitCode,
on('exit'), hrtime, …), `TextEncoder/Decoder`, `atob/btoa`, `Blob`, `fetch` (local files and `data:` URLs), `Image`,
`createImageBitmap`, `FontFace`, `DOMMatrix`, `Event`/`MouseEvent`/`PointerEvent`/`KeyboardEvent`/`WheelEvent`, minimal
`window`/`document`/`navigator`/`localStorage`. `document.getElementById(...)` and `querySelector('canvas')` return the global
`canvas`, so typical browser demos work as-is. The `OniJS` namespace exposes `readFile`, `writeFile`, `loadFont`, `setTitle`, `quit`.

Extensions: `canvas.toBuffer(mime)` (ArrayBuffer), `canvas.save(path)`.

## Canvas 2D coverage

| Area | Status |
|---|---|
| Rects, paths, `arc/arcTo/ellipse/roundRect/bezier/quadratic`, `Path2D` (incl. SVG path strings, `addPath`) | ✅ |
| `fill`/`stroke`/`clip` with nonzero & evenodd, `isPointInPath/Stroke` | ✅ |
| Line width, caps, joins, miter limit, dashes + offset | ✅ |
| Linear / radial (two-circle) / conic gradients, patterns (all repeat modes, `setTransform`) | ✅ |
| `globalAlpha`, all 26 `globalCompositeOperation` modes (Porter-Duff + blend modes) | ✅ |
| Shadows (`shadowBlur/Color/OffsetX/Y`) | ✅ |
| `save/restore/reset`, full transform API, `getTransform` → `DOMMatrix`; path stays anchored across CTM changes (as the spec requires) | ✅ |
| `drawImage` (3/5/9 arg), `imageSmoothingEnabled`, `ImageData`, `get/put/createImageData` | ✅ |
| Text: `fillText/strokeText/measureText`, `font` shorthand, align/baseline, `letterSpacing`, kerning (`kern` table), `maxWidth`, system + custom fonts (`FontFace`) | ✅ Latin & other simple scripts |
| `OffscreenCanvas`, `ImageBitmap`, `toDataURL/toBlob/convertToBlob`, PNG/JPEG/BMP/GIF/TGA decode | ✅ |
| `filter` (`blur()`, `grayscale()`, …) | ⚠️ property is stored, **not applied yet** |
| Complex text shaping (Bengali, Arabic, Devanagari, ligatures, bidi) | ❌ needs HarfBuzz (see roadmap) |
| `fetch` over http(s), WebGL, WebAudio, DOM tree | ❌ not in scope yet |

## How it works

```
script.js ── QuickJS ── bootstrap.js (DOM-ish compat layer) ── js_canvas.c (bindings)
                                                                   │
                       canvas core (src/canvas): path → flatten → stroke → raster → blit
                                                                   │  premultiplied RGBA8 pixmap
                                              runtime.c: timers, rAF, events, dirty-rect present
                                                                   │
                                              platform_sdl.c (window/input)  |  platform_null.c (headless)
```

* **Rasterizer:** per-scanline *exact signed-area* coverage accumulation (the approach used by FreeType/font-rs) — true analytic
  antialiasing with no supersampling, cost proportional to edges × rows. Sparse rows are split into spans so empty gaps are skipped.
* **Stroker:** emits a union of consistently-oriented polygons (segment quads, join wedges, caps) filled with the non-zero rule;
  handles any transform because stroking happens in user space.
* **Compositing:** premultiplied 8-bit, SWAR (two channels per 32-bit op) source-over fast paths; exact Porter-Duff algebra for the rest.
* **Presenting:** only the dirty rectangle is uploaded to an SDL streaming texture; frames are drawn only when something changed.

## Performance (single 2.3 GHz Xeon core, 1280×720 canvas, `-O2`)

| Operation | time |
|---|---|
| `fillRect` 50×50 | 7 µs |
| full-screen opaque / 10 %-alpha fill | 0.4 ms / 2.4 ms |
| filled circle r=20 / r=100 | 7 µs / 48 µs |
| 200 px line, 2 px wide | 18 µs |
| `fillText`, 20 chars | 41 µs |
| `drawImage` 64×64 (integer / fractional position) | 18 µs / 44 µs |
| 1000 rects per frame | 2.6 ms |

Run `oni --headless bench/bench.js` to measure your own device.

## Tests

`make test` runs `tests/api_test.mjs` (54 spec-behaviour checks: serialization, state, transforms, paths, strokes, gradients,
compositing, image data, text, async) and `tests/robust_test.mjs` (18 hostile-input checks). Both also pass under
`make DEBUG=1` (AddressSanitizer + UBSan, leak checking on).

## Roadmap (in priority order)

1. **Verify & polish the SDL window path** on Windows/macOS/Linux (the code compiles against SDL3 headers; it has not been run — see notes).
2. **Run the Web Platform Tests** canvas suite and pixel-diff against Chrome to find the remaining compatibility gaps.
3. **HarfBuzz + FreeType + SheenBidi + libunibreak** for complex scripts and font fallback; `filter` implementation.
4. **SIMD** (SSE2/NEON) blend loops and multi-threaded tile rasterization; optional GPU backend behind the same `RowFn` interface.
5. Android / iOS / WebAssembly targets; `oni build` (bytecode precompile, single-file packaging); optional JavaScriptCore backend for JIT-speed heavy scripts.

## Layout

```
src/canvas/   path.c stroke.c raster.c paint.c context.c font.c     the 2D engine (no JS, no window)
src/          runtime.c js_canvas.c image_io.c main.c                 runtime, bindings, CLI
src/js/       bootstrap.js                                            web-compat layer (embedded into the binary)
src/platform/ platform_sdl.c platform_null.c                          window/input backends
tests/ bench/ examples/                                               tests, benchmarks, demos
```
