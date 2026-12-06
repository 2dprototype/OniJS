# `ffi` and native plugins

Two ways to call native code from OniJS: **FFI** (call functions in any shared library) and **plugins** (shared libraries built
against `include/oni_plugin.h` that export JS-callable functions directly).

## ffi
```js
import ffi from 'ffi';
const lib = ffi.dlopen('msvcrt.dll', {            // libc.so.6 / libc.dylib elsewhere
  strlen: { args: ['cstring'], returns: 'u64' },
  qsort:  { args: ['ptr', 'u64', 'u64', 'ptr'], returns: 'void' },
});
lib.strlen('OniJS');                              // 5
```
`dlopen(path, symbols)` loads the library (throws `ReferenceError` if missing) and returns an object with one function per
symbol found. Symbols missing from the library are skipped.

**Types** (`args` / `returns`): `i8 i16 i32 i64 u8 u16 u32 u64` (also `int8`…`uint64`), `f32`/`float`, `f64`/`double`,
`ptr`/`pointer`, `cstring`/`str`/`char*`, `void`. Pointers are passed as numbers; pass a typed array/ArrayBuffer through `ffi.ptr()`.

| Function | Description |
|---|---|
| `callback({ args, returns }, fn)` | Wrap a JS function as a C function pointer; use `.ptr` as the address (e.g. qsort comparator). |
| `alloc(n)` / `free(p)` | Native heap memory. |
| `ptr(typedArrayOrBuffer)` | Address of a buffer's data (keep the buffer alive!). |
| `readCString(p)` | NUL-terminated string at address. |
| `readI32(p, off)`, `writeI32(p, off, v)`, `readF64(p, off)`, `writeF64(p, off, v)` | Raw memory access. |
| `sizeof(type)` | Size of a type name. |
| `compile({ source, cpp, out, symbols })` | Compile C/C++ source with the system `gcc`/`g++` (`-shared -O2 -Iinclude`) and load it as a plugin. Requires a compiler on `PATH` and the `include/` folder in the working directory. |
| `loadPlugin(path)` | Load a plugin library and return its exports. |
| `NULL` | `0`. |

FFI is unchecked: wrong signatures or bad pointers crash the process.

## Plugin SDK — `include/oni_plugin.h`
ABI-stable and header-only: no linking against `oni` or QuickJS. A plugin exports one function:

```c
#include "oni_plugin.h"
static OniVal add(const OniPluginAPI *api, void *ctx, OniArgs *args) {
    return api->val_i32(ctx, api->arg_i32(ctx, args, 0) + api->arg_i32(ctx, args, 1));
}
ONI_PLUGIN_INIT(api, ctx, exports) {
    api->export_fn(ctx, exports, "add", add, 2);
    api->export_val(ctx, exports, "VERSION", api->val_i32(ctx, 1));
    return 0;                       // non-zero = init failed
}
```
Build: `gcc -shared -O2 -Iinclude plugin.c -o plugin.dll` (`.so`/`.dylib` elsewhere). Use it:

```js
import plugin from './plugin.dll';     // or: import { add } from './plugin.dll'; or ffi.loadPlugin('./plugin.dll')
plugin.add(2, 3);
```
`ONI_PLUGIN_ABI_VERSION` is `1`.

### `OniPluginAPI` members
| Group | Members |
|---|---|
| Exports | `export_fn(ctx, exports, name, fn, argc)`, `export_val(ctx, exports, name, val)` |
| Arguments | `argc(args)`, `arg_i32`, `arg_i64`, `arg_f64`, `arg_bool`, `arg_str` (free with `free_str`), `arg_bytes(ctx, args, i, &len)` (TypedArray/ArrayBuffer view, not copied) |
| Values | `val_undefined`, `val_null`, `val_bool`, `val_i32`, `val_i64`, `val_f64`, `val_str`, `val_bytes` (copies into an ArrayBuffer), `val_obj`, `obj_set`, `val_arr`, `arr_push` |
| Errors | `throw_err(ctx, msg)` – return its result to throw a JS `Error` |

`OniVal` is an opaque carrier of a QuickJS value; never inspect it. A plugin function has the signature
`OniVal fn(const OniPluginAPI *api, void *ctx, OniArgs *args)`.
