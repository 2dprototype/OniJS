# OniJS Documentation

| Doc | Covers |
|---|---|
| [cli.md](cli.md) | `oni` command line, script/module loading, exit behaviour |
| [globals.md](globals.md) | Global objects: timers, `process`, `console`, events, `fetch`, `document`/`window` shims, storage |
| [oni.md](oni.md) | `oni` / `OniJS` module: files, fonts, window control, clipboard, eval |
| [canvas.md](canvas.md) | `canvas` module and the Canvas 2D API (+ OniJS extensions) |
| [fs-os-path.md](fs-os-path.md) | `fs`, `fs/promises`, `os`, `path` |
| [networking.md](networking.md) | `fetch`, `http`, `https`, `ws`/`WebSocket`, `net`, `dgram`, `dns`, `socket` |
| [sdl.md](sdl.md) | `sdl` module (native SDL3 bindings) |
| [win32.md](win32.md) | `win32` module (native Windows GUI, Windows only) |
| [ffi-plugins.md](ffi-plugins.md) | `ffi` module, native plugin SDK (`oni_plugin.h`), `.dll/.so` imports |
| [opengl.md](opengl.md) | `plugins/oni_gl.c` OpenGL 3.3+ plugin (Windows) |
| [quickjs.md](quickjs.md) | Full JavaScript language/syntax/feature reference for the embedded QuickJS-ng engine |

## Importing modules

Every built-in module is available as an ES import (with or without a `node:` prefix) and most are also globals:

```js
import oni from 'oni';
import { canvas, Path2D } from 'canvas';
import fs from 'fs';            // or: import { readFileSync } from 'node:fs';
import * as sdl from 'sdl';
import ffi from 'ffi';
import gl from './build/oni_gl.dll';   // native plugin import
```

Built-in module names: `canvas`, `oni`, `fs`, `fs/promises`, `os`, `path`, `http`, `https`, `ws`, `net`, `dgram`,
`dns`, `socket`, `sdl`, `win32`, `ffi`. `sdl` exists only in SDL-enabled builds and `win32` only on Windows; importing a
missing module throws `ReferenceError: module '<name>' is not available on this platform`.
Modules are exposed both as a default export (the whole object) and as named exports of its properties.
