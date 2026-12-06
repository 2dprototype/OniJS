/*
 * OniJS Native C/C++ Plugin SDK (Header-Only, ABI-Stable).
 * Plugins compile into a shared library (.dll / .so / .dylib) without linking
 * against oni.exe or QuickJS.
 *
 * Example (C++):
 *   #include "oni_plugin.h"
 *   static OniVal add(const OniPluginAPI *api, void *ctx, OniArgs *args) {
 *       return api->val_i32(ctx, api->arg_i32(ctx, args, 0) + api->arg_i32(ctx, args, 1));
 *   }
 *   ONI_PLUGIN_INIT(api, ctx, exports) {
 *       api->export_fn(ctx, exports, "add", add, 2);
 *       return 0;
 *   }
 */
#ifndef ONI_PLUGIN_H
#define ONI_PLUGIN_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ONI_PLUGIN_ABI_VERSION 2

#ifdef _WIN32
#define ONI_EXPORT __declspec(dllexport)
#else
#define ONI_EXPORT __attribute__((visibility("default")))
#endif

/* Opaque 64-bit boxed JSValue carrier (exact binary layout of QuickJS JSValue) */
typedef struct OniVal {
    uint64_t lo;
    uint64_t hi;
} OniVal;

typedef struct OniArgs OniArgs;
typedef struct OniPluginAPI OniPluginAPI;
typedef OniVal (*OniPluginFn)(const OniPluginAPI *api, void *ctx, OniArgs *args);

struct OniPluginAPI {
    uint32_t abi_version;

    /* Exports */
    void (*export_fn)(void *ctx, OniVal exports, const char *name, OniPluginFn fn, int argc);
    void (*export_val)(void *ctx, OniVal exports, const char *name, OniVal val);

    /* Arguments */
    int      (*argc)(OniArgs *args);
    int32_t  (*arg_i32)(void *ctx, OniArgs *args, int index);
    int64_t  (*arg_i64)(void *ctx, OniArgs *args, int index);
    double   (*arg_f64)(void *ctx, OniArgs *args, int index);
    bool     (*arg_bool)(void *ctx, OniArgs *args, int index);
    char    *(*arg_str)(void *ctx, OniArgs *args, int index); /* caller frees with api->free_str */
    void     (*free_str)(void *ctx, const char *s);
    const uint8_t *(*arg_bytes)(void *ctx, OniArgs *args, int index, size_t *out_len);

    /* Value constructors */
    OniVal (*val_undefined)(void);
    OniVal (*val_null)(void);
    OniVal (*val_bool)(bool b);
    OniVal (*val_i32)(void *ctx, int32_t v);
    OniVal (*val_i64)(void *ctx, int64_t v);
    OniVal (*val_f64)(void *ctx, double v);
    OniVal (*val_str)(void *ctx, const char *s);
    OniVal (*val_bytes)(void *ctx, const void *data, size_t len);
    OniVal (*val_obj)(void *ctx);
    void   (*obj_set)(void *ctx, OniVal obj, const char *key, OniVal val);
    OniVal (*val_arr)(void *ctx);
    void   (*arr_push)(void *ctx, OniVal arr, OniVal val);
    OniVal (*throw_err)(void *ctx, const char *msg);

    /* Appended (ABI-compatible, check api->abi_version >= 2 before use):
     * evaluates `code` (a global script that must evaluate to a function) and calls it with `arg`.
     * Returns the call's result (or an exception value). */
    OniVal (*eval_fn)(void *ctx, const char *code, size_t len, const char *filename, OniVal arg);
};

typedef int (*OniPluginInitFn)(const OniPluginAPI *api, void *ctx, OniVal exports);

#ifdef __cplusplus
#define ONI_EXTERN_C extern "C"
#else
#define ONI_EXTERN_C
#endif

#define ONI_PLUGIN_INIT(api_var, ctx_var, exports_var) \
    ONI_EXTERN_C ONI_EXPORT int oni_plugin_init(const OniPluginAPI *api_var, void *ctx_var, OniVal exports_var)

#ifdef __cplusplus
}
#endif
#endif /* ONI_PLUGIN_H */
