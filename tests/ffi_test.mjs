import ffi from 'ffi';
import fs from 'fs';
import os from 'os';
import path from 'path';

const assert = {
  ok(v, msg) { if (!v) throw new Error(msg || 'assertion failed'); },
  equal(a, b, msg) { if (a !== b) throw new Error(msg || `${a} !== ${b}`); },
};

let passed = 0, failed = 0;
function test(name, fn) {
  try { fn(); passed++; }
  catch (e) { failed++; console.error('FAIL', name + ':', e.message || e); }
}

test('ffi.dlopen msvcrt.dll + strlen + abs + qsort callback', () => {
  assert.equal(globalThis.ffi, undefined);
  const crt = ffi.dlopen('msvcrt.dll', {
    strlen: { args: ['cstring'], returns: 'u64' },
    abs: { args: ['i32'], returns: 'i32' },
    qsort: { args: ['ptr', 'u64', 'u64', 'ptr'], returns: 'void' },
  });
  assert.equal(crt.strlen('OniJS'), 5);
  assert.equal(crt.abs(-42), 42);

  const arr = new Int32Array([50, 10, 40, 20, 30]);
  const cmp = ffi.callback({ args: ['ptr', 'ptr'], returns: 'i32' }, (a, b) => {
    return ffi.readI32(a) - ffi.readI32(b);
  });
  crt.qsort(ffi.ptr(arr), arr.length, 4, cmp.ptr);
  assert.equal(Array.from(arr).join(','), '10,20,30,40,50');
});

test('ffi memory & pointer helpers', () => {
  const p = ffi.alloc(16);
  assert.ok(p !== 0);
  ffi.writeI32(p, 123456, 0);
  ffi.writeF64(p, 3.14159, 8);
  assert.equal(ffi.readI32(p, 0), 123456);
  assert.ok(Math.abs(ffi.readF64(p, 8) - 3.14159) < 1e-9);
  ffi.free(p);
});

test('ffi.compile C++ plugin (oni_plugin.h) & plain C FFI', () => {
  const mod = ffi.compile({
    cpp: true,
    source: `
      #include <string>
      #include <vector>
      #include "oni_plugin.h"

      static OniVal cpp_sum(const OniPluginAPI *api, void *ctx, OniArgs *args) {
        double a = api->arg_f64(ctx, args, 0);
        double b = api->arg_f64(ctx, args, 1);
        return api->val_f64(ctx, a + b);
      }

      static OniVal cpp_greet(const OniPluginAPI *api, void *ctx, OniArgs *args) {
        char *s = api->arg_str(ctx, args, 0);
        std::string out = std::string("Hello from C++, ") + (s ? s : "") + "!";
        api->free_str(ctx, s);
        return api->val_str(ctx, out.c_str());
      }

      ONI_PLUGIN_INIT(api, ctx, exports) {
        api->export_fn(ctx, exports, "sum", cpp_sum, 2);
        api->export_fn(ctx, exports, "greet", cpp_greet, 1);
        return 0;
      }
    `,
  });
  assert.equal(mod.sum(12.5, 7.5), 20);
  assert.equal(mod.greet('OniJS'), 'Hello from C++, OniJS!');

  const plain = ffi.compile({
    cpp: false,
    source: `
      __declspec(dllexport) int mul(int a, int b) { return a * b; }
    `,
    symbols: {
      mul: { args: ['i32', 'i32'], returns: 'i32' },
    },
  });
  assert.equal(plain.mul(6, 7), 42);
});

console.log(`ffi_test: ${passed} passed, ${failed} failed`);
if (failed) process.exit(1);
