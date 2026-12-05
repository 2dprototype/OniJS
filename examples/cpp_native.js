// Writing and loading C and C++ native libraries in OniJS
import ffi from 'ffi';

// 1. Call standard OS DLLs directly with ffi.dlopen
const crt = ffi.dlopen('msvcrt.dll', {
  strlen: { args: ['cstring'], returns: 'u64' },
  qsort: { args: ['ptr', 'u64', 'u64', 'ptr'], returns: 'void' },
});
console.log('msvcrt strlen("OniJS") =', crt.strlen('OniJS'));

const nums = new Int32Array([42, 7, 19, 3, 99, 15]);
const cmp = ffi.callback({ args: ['ptr', 'ptr'], returns: 'i32' }, (a, b) => ffi.readI32(a) - ffi.readI32(b));
crt.qsort(ffi.ptr(nums), nums.length, 4, cmp.ptr);
console.log('qsort via JS callback:', Array.from(nums));

// 2. Compile & load a C++ plugin using include/oni_plugin.h
const cppPlugin = ffi.compile({
  cpp: true,
  source: `
    #include <vector>
    #include <numeric>
    #include "oni_plugin.h"

    static OniVal dot_product(const OniPluginAPI *api, void *ctx, OniArgs *args) {
      size_t n1 = 0, n2 = 0;
      const float *a = (const float *)api->arg_bytes(ctx, args, 0, &n1);
      const float *b = (const float *)api->arg_bytes(ctx, args, 1, &n2);
      size_t count = (n1 < n2 ? n1 : n2) / sizeof(float);
      double sum = 0;
      for (size_t i = 0; i < count; i++) sum += (double)a[i] * (double)b[i];
      return api->val_f64(ctx, sum);
    }

    ONI_PLUGIN_INIT(api, ctx, exports) {
      api->export_fn(ctx, exports, "dot", dot_product, 2);
      return 0;
    }
  `,
});

const a = new Float32Array([1, 2, 3, 4]);
const b = new Float32Array([10, 20, 30, 40]);
console.log('C++ SIMD/Float32 dot product =', cppPlugin.dot(a, b));
