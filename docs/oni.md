# `oni` module / `OniJS` global

```js
import oni from 'oni';       // same object as globalThis.OniJS
```

## Info
| Member | Description |
|---|---|
| `version`, `platform`, `arch` | `"0.1.0"`, `win32|linux|darwin`, `x64|arm64|...` |
| `backend` | Platform backend name (`sdl` or `null` for headless) |
| `headless` | `true` if started with `--headless` |
| `canvas` | The screen canvas (same as global `canvas`) |

## Files & code
* `readFile(path)` → `Uint8Array`; `readTextFile(path)` → `string`
* `writeFile(path, data)` (string or bytes); `exists(path)` → `boolean`
* `eval(code, filename?)` – evaluate a script in the global scope
* `loadFont(family, source, { weight, style })` – register a TTF for `ctx.font` / `FontFace` (source: path, bytes or URL; `weight` `'bold'` or number, `style` `'italic'|'normal'`)
* `quit(code = 0)`

## Window control (no-ops when headless)
`setTitle(t)`, `setSize(w,h)`, `setMinSize`, `setMaxSize`, `setPosition(x,y)`, `getPosition()` → `{x,y}`,
`setFullscreen(b)`, `isFullscreen()`, `setBordered(b)`, `setResizable(b)`, `setAlwaysOnTop(b)`, `setOpacity(0..1)`,
`minimize()`, `maximize()`, `restore()`, `show()`, `hide()`, `focus()`, `setVsync(interval = 1)`, `getDisplayScale()`,
`setCursorVisible(b)`, `setCursor(name)`, `setRelativeMouse(b)`, `getClipboard()`, `setClipboard(text)`.
