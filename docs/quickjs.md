# QuickJS-ng language & feature reference

OniJS embeds **QuickJS-ng 0.18** (`third_party/quickjs`), a small, fast, embeddable ES2023+ engine (bytecode interpreter,
reference-counting GC with cycle collection, no JIT). This page documents what JavaScript you can write in OniJS.
The OniJS host adds the globals/modules in the other docs; **QuickJS's own `std`/`os` libraries (`quickjs-libc`) are not
included** — use `fs`, `os`, `path`, `process`, `console` from OniJS instead. There is no `Intl`, no `Temporal`, no `ShadowRealm`, no `eval`-free sandbox.

Engine limits set by OniJS: stack 8 MiB (`JS_SetMaxStackSize`), no memory cap. Unhandled promise rejections are reported to stderr.

## 1. Syntax

### Lexical
Unicode identifiers (`\u` escapes, ID_Start/ID_Continue), `//` and `/* */` comments, HTML-like comments in scripts, hashbang (`#!`) first line,
automatic semicolon insertion, strict mode (`"use strict"`; modules are always strict), numeric literals with separators (`1_000`),
binary/octal/hex (`0b 0o 0x`), BigInt (`123n`), legacy octal in sloppy mode, template literals (tagged, `String.raw`), regex literals with flags `d g i m s u v y`.

### Declarations & scope
`var`, `let`, `const`, function/class declarations, block scoping, TDZ, hoisting, labeled statements, `with` and `debugger` (sloppy mode; `debugger` is a no-op).
`using` / `await using` (explicit resource management, with `Symbol.dispose` / `Symbol.asyncDispose`, `DisposableStack`, `AsyncDisposableStack`, `SuppressedError`).

### Expressions & operators
Arithmetic, `**`, bitwise, `>>>`, comparison, `??`, `?.` (optional chaining incl. calls and brackets), logical assignment `&&= ||= ??=`,
comma, `void`, `typeof`, `delete`, `in`, `#priv in obj`, `instanceof` (with `Symbol.hasInstance`), spread/rest (`...`), exponent assignment,
`new.target`, `import.meta`, dynamic `import()`, `super`, `yield`/`yield*`, `await`.

### Destructuring
Array and object patterns, defaults, nested, rest elements/properties, computed keys; in declarations, assignments, parameters, `for-of`, `catch`.

### Functions
Function declarations/expressions, arrow functions, default and rest parameters, `arguments`, getters/setters, method shorthand,
generators `function*`, async functions, async generators `async function*`, `Function.prototype.call/apply/bind/toString`, `new Function(...)`.

### Classes
`class A extends B { constructor(){}; method(){}; static s(){}; get x(){}; set x(v){}; #priv; #m(){}; static #sp; field = 1; static field = 2; static { ... } }`
— public/private/static fields and methods, accessors, private brand checks, `static` blocks, `extends` any constructor (incl. built-ins like `Array`, `Error`, `Promise`), `super()` and `super.x`, `accessor` is **not** supported (decorators are not supported).

### Control flow
`if/else`, `switch`, `for`, `for-in`, `for-of`, `for await`, `while`, `do-while`, `break/continue` with labels, `try/catch/finally` (optional catch binding), `throw`.

### Modules
ES modules: `import x from`, `import * as ns`, `import { a as b }`, `export default/const/function/class`, `export { a as b }`, `export * from`, `export * as ns from`, re-exports,
top-level `await`, import attributes (`import data from './x.json' with { type: 'json' }`), cyclic imports, `import.meta`, dynamic `import()`.
(OniJS resolves specifiers: built-ins, relative/absolute `.js/.mjs/.json`, native plugins — see [cli.md](cli.md).)

## 2. Standard library

**Fundamental**: `Object`, `Function`, `Boolean`, `Symbol` (well-known: `iterator asyncIterator hasInstance isConcatSpreadable match matchAll replace search species split toPrimitive toStringTag unscopables dispose asyncDispose`), `Error` types (`Error TypeError RangeError SyntaxError ReferenceError EvalError URIError AggregateError SuppressedError InternalError`) with `cause`, `stack`, `Error.captureStackTrace`, `Error.isError`.
`Object`: `assign create defineProperty/ies entries freeze fromEntries getOwnPropertyDescriptor(s) getOwnPropertyNames getOwnPropertySymbols getPrototypeOf groupBy hasOwn is isExtensible isFrozen isSealed keys preventExtensions seal setPrototypeOf values`, `__proto__`, `__defineGetter__` family.

**Numbers & text**: `Number` (`EPSILON isInteger isSafeInteger parseFloat parseInt MAX_SAFE_INTEGER` …), `Math` (all ES functions, `Math.f16round`, `Math.sumPrecise`), `BigInt` (`asIntN asUintN`), `String`
(`at codePointAt normalize padStart padEnd replaceAll matchAll isWellFormed toWellFormed localeCompare` (basic), `raw`, `fromCodePoint`, Annex-B HTML methods `anchor big …`, `substr`, `trimLeft`), `RegExp`, `Date`, `escape/unescape`, `encodeURI(Component)/decodeURI(Component)`, `parseInt/parseFloat`, `isNaN/isFinite`, `globalThis`.

**RegExp** (`libregexp`): flags `d g i m s u v y`; named groups, lookahead/lookbehind, backreferences (incl. named), Unicode property escapes (`\p{Script=Greek}`, `\p{L}`), set operations and string properties in `v` mode, `lastIndex`, `RegExp.escape`, match indices (`hasIndices`), `Symbol.match/replace/split/search`. Case folding and Unicode tables are built in (`libunicode`).

**Collections**: `Array` (`at copyWithin entries fill filter find findIndex findLast findLastIndex flat flatMap includes indexOf join keys lastIndexOf map pop push reduce reduceRight reverse shift slice some sort splice toReversed toSorted toSpliced unshift values with`, `Array.from/of/isArray`, `Array.fromAsync`),
`Map`, `Set` (with ES2025 set methods `union intersection difference symmetricDifference isSubsetOf isSupersetOf isDisjointFrom`), `Map.groupBy`, `Map/WeakMap.prototype.getOrInsert / getOrInsertComputed`, `WeakMap`, `WeakSet`, `WeakRef`, `FinalizationRegistry`.

**Binary data**: `ArrayBuffer` (resizable, `transfer`, `transferToFixedLength`, `detached`), `SharedArrayBuffer`, `DataView` (incl. `getFloat16`), `Atomics`, typed arrays `Int8Array Uint8Array Uint8ClampedArray Int16Array Uint16Array Int32Array Uint32Array Float16Array Float32Array Float64Array BigInt64Array BigUint64Array` with all methods (`toSorted`, `with`, `findLast`, `at`, …) and `Uint8Array.fromBase64/toBase64/fromHex/toHex`.

**Control abstraction**: `Promise` (`all allSettled any race reject resolve withResolvers try`, `then/catch/finally`), `async/await`, generators, `Iterator` helpers (`Iterator.from`, `Iterator.concat`, `.map .filter .take .drop .flatMap .reduce .toArray .forEach .some .every .find`) and `AsyncIterator` protocol, `Proxy`, `Reflect` (all traps/methods).

**Structured text**: `JSON` (`parse` with reviver, `stringify` with replacer/space, `JSON.rawJSON`, `JSON.isRawJSON`, well-formed stringify).

**Meta**: Property attributes/descriptors, accessors, `Symbol.species`, `Function.prototype.toString` returns source text, `Object.prototype.__lookupGetter__`, tail-less recursion limited by stack size.

Host-provided but not part of the engine: `console`, timers, `TextEncoder`, `fetch`, `URL` (**not provided**), `structuredClone` (**not provided**), `AbortController` (**not provided**) — check [globals.md](globals.md) before relying on a web API.

## 3. Behaviour notes
* **Numbers**: 64-bit IEEE doubles with int32 fast paths; BigInt is arbitrary precision. `dtoa` gives exact shortest round-trip number printing.
* **Job queue**: promise jobs run after the current script/callback (microtask checkpoint), before the next timer.
* **GC**: reference counting + cycle collection; `FinalizationRegistry` callbacks are not guaranteed to run before exit.
* **Stack traces**: `err.stack` holds `at fn (file:line:col)` lines; the engine tracks line/column for scripts and modules.
* **Bytecode**: the engine can serialise/deserialise precompiled bytecode (`JS_WriteObject`/`JS_ReadObject`); OniJS does not expose this yet (roadmap: `oni build`).
* **Performance**: much slower than a JIT for hot loops; keep heavy work in canvas natives, typed arrays, or native plugins.

## 4. Embedding C API (for people extending OniJS)
Header: `third_party/quickjs/quickjs.h`. Core objects: `JSRuntime` (`JS_NewRuntime`, `JS_SetMemoryLimit`, `JS_SetMaxStackSize`, `JS_RunGC`, `JS_FreeRuntime`),
`JSContext` (`JS_NewContext`, `JS_FreeContext`), `JSValue` (ref-counted: `JS_DupValue`, `JS_FreeValue`).

| Task | API |
|---|---|
| Evaluate | `JS_Eval(ctx, src, len, filename, flags)` with `JS_EVAL_TYPE_GLOBAL / _MODULE`, `JS_EVAL_FLAG_STRICT`, `JS_EVAL_FLAG_COMPILE_ONLY`, `JS_EVAL_FLAG_ASYNC`; `JS_EvalFunction` |
| Values | `JS_NewInt32/Int64/Float64/BigInt64/String/StringLen/Object/Array/ArrayBuffer`, `JS_ToInt32/Int64/Float64/CString` (free with `JS_FreeCString`), `JS_IsString/Object/Exception/Undefined/Function/Array` |
| Properties | `JS_GetPropertyStr`, `JS_SetPropertyStr`, `JS_GetProperty/SetProperty(atom)`, `JS_DefinePropertyValue`, `JS_GetOwnPropertyNames`, `JS_NewAtom/FreeAtom` |
| Functions | `JS_NewCFunction`, `JS_NewCFunctionMagic`, `JS_NewCFunctionData` (closures), `JS_CFUNC_DEF/JS_PROP_INT64_DEF/…` + `JS_SetPropertyFunctionList` |
| Calls | `JS_Call`, `JS_Invoke`, `JS_CallConstructor` |
| Errors | `JS_Throw`, `JS_ThrowTypeError/RangeError/ReferenceError/InternalError`, `JS_GetException`, `JS_IsError` |
| Classes | `JS_NewClassID`, `JS_NewClass(rt, id, &JSClassDef)`, `JS_NewObjectClass`, `JS_SetOpaque/GetOpaque` — finalizer and GC-mark callbacks |
| Promises/jobs | `JS_NewPromiseCapability`, `JS_ExecutePendingJob`, `JS_SetHostPromiseRejectionTracker` |
| Modules | `JS_SetModuleLoaderFunc2(rt, normalize, loader, check_attrs, opaque)`, `JS_NewCModule`, `JS_AddModuleExport`, `JS_SetModuleExport` |
| Bytecode | `JS_WriteObject`, `JS_ReadObject` |

OniJS' own use: `src/runtime.c` creates the runtime, registers the module loader (built-ins resolved through `globalThis.__oniModules`),
installs native namespaces (`js_canvas.c`, `js_net.c`, `js_fs_os.c`, `js_ffi.c`, `js_sdl.c`, `js_win32.c`), then evaluates the embedded `bootstrap.js` before the user script.

## 5. Language tips specific to OniJS
* Classic scripts: top-level `const`/`let` are *not* properties of `globalThis`; top-level `function`/`var` are.
* Use `.mjs` (or an `import` line) for top-level `await`.
* `class`/`async`/destructuring/optional chaining all work, so browser ES2023 code needs no transpiling. Avoid `Intl.*`, `Temporal`, `URL`, `structuredClone` (not present).
* BigInt and typed arrays are fast paths for pixel and binary work; `Uint8ClampedArray` backs `ImageData`.
