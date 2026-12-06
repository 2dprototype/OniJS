# Global objects (bootstrap.js)

OniJS ships a JS compatibility layer (`src/js/bootstrap.js`, embedded in the binary) providing browser- and Node-style globals
on top of the native core.

## Canvas / graphics
`canvas` (the screen canvas, also `OniJS.canvas`), `OffscreenCanvas`, `OffscreenCanvasRenderingContext2D`,
`CanvasRenderingContext2D`, `Path2D`, `ImageData`, `ImageBitmap`, `createImageBitmap(src)`, `Image`/`HTMLImageElement`,
`DOMMatrix`, `FontFace`. See [canvas.md](canvas.md).

## Timers & scheduling
`setTimeout`, `clearTimeout`, `setInterval`, `clearInterval`, `setImmediate`, `clearImmediate`, `queueMicrotask`,
`requestAnimationFrame`, `cancelAnimationFrame`, `requestIdleCallback`, `cancelIdleCallback`.
`performance.now()` (ms, high-res), `performance.timeOrigin`; `mark/measure/getEntriesByName` are no-op stubs.

## `console`
`log`, `info`, `debug` (stdout), `warn`, `error` (stderr) plus the usual helpers. Objects are formatted by an internal inspector.
Also `reportError(err)`.

## `process`
`argv` (script args), `env`, `platform` (`win32|linux|darwin`), `arch`, `version`, `versions` (`oni`, `quickjs`), `pid`,
`title`, `exitCode`, `cwd()`, `exit(code)`, `nextTick(fn, ...args)`, `hrtime([prev])`, `uptime()`,
`memoryUsage()` (zeros), `stdout.write`, `stderr.write`, `on('exit', fn)` / `once`, `emitWarning`.

## Encoding / data
`TextEncoder`, `TextDecoder` (UTF-8), `atob`, `btoa`, `Blob` (`size`, `type`, `text()`, `arrayBuffer()`, `slice()`),
`Headers`, `Response`, `DOMException`.

## Networking
`fetch` (http, https, `file:`, `data:`), `WebSocket`. Full details in [networking.md](networking.md).

## Events
`EventTarget` (`addEventListener/removeEventListener/dispatchEvent`) and `Event`, `UIEvent`, `MouseEvent`, `PointerEvent`,
`WheelEvent`, `KeyboardEvent`, ... Canvas input events are dispatched on `canvas` and `window`/`document`:
`mousedown mouseup mousemove click wheel keydown keyup pointer* resize` etc., with browser-style fields (`clientX`, `key`, `code`, ...).

## Browser shims
* `window` (= `globalThis`), `self`, `document` (`getElementById`, `querySelector('canvas')` and `createElement('canvas')` return canvases), `navigator`
  (`userAgent`, `language`, `hardwareConcurrency`, `clipboard.readText/writeText`, `getGamepads`), `location`, `history`, `screen`,
  `matchMedia`, `getComputedStyle`, `scrollTo`, `moveTo`, `resizeTo`, `close`, `prompt`.
* `localStorage`, `sessionStorage` (`Storage`: in-memory).
* `ResizeObserver`, `MutationObserver`, `IntersectionObserver`, `Node` – inert stubs so libraries don't crash.

## Native / system objects
`OniJS` (see [oni.md](oni.md)); modules `fs`, `os`, `path`, ... are import-only ([fs-os-path.md](fs-os-path.md)).
