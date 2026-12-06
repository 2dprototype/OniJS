# Command line

```
oni [options] <script.js|script.mjs> [args...]
```

| Option | Meaning |
|---|---|
| `--headless` | No window. Rendering is offscreen: servers, tests, CI, screenshots. |
| `--size WxH` | Initial size of the global `canvas` (default `800x600`). |
| `--title TEXT` | Window title (default `OniJS`). |
| `--frames N` | Exit after N animation frames. |
| `--fps N` | Target frame rate for `requestAnimationFrame` (default 60). |
| `--no-throttle` | Do not pace `requestAnimationFrame` (benchmarks). |
| `--screenshot FILE` | Save the global `canvas` as PNG when the program ends. |
| `-v`, `--version` | Print version (`OniJS 0.1.0`). |
| `-h`, `--help` | Usage. |

Options must come before the script path. Everything after the script is passed to the script in `process.argv`.
Exit code: `0` normally, `2` for bad CLI usage, otherwise `process.exitCode` / the code given to `process.exit()` / `OniJS.quit()`.

## Script vs. module

* Files ending in `.mjs`, or containing `import`/`export` at the start of a line, are **ES modules**.
  Others are **classic scripts** (`this === globalThis`, top-level `var`/`function` become globals, like a `<script>` tag).
* Module specifiers: built-ins (see [README](README.md)), relative/absolute paths to `.js`, `.mjs`, `.json`, and native
  `.dll` / `.so` / `.dylib` plugins ([ffi-plugins.md](ffi-plugins.md)).
* `import.meta.url`, `import.meta.dirname`, `import.meta.filename` are set.

## Lifetime / event loop

The program keeps running while there are pending timers, pending network/socket handles, or while a window is open.
A window program exits when the window is closed. Rendering is **on demand**: a frame is presented only when the canvas
changed (dirty-rect upload), so an idle window uses ~0 CPU. In `--headless` mode the loop ends when nothing is pending.
Uncaught exceptions and unhandled promise rejections are reported to stderr.
`process.on('exit', fn)` handlers run at shutdown.
