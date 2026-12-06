/*
 * OniJS Native FFI & C/C++ Plugin Loader (`ffi` module + `.dll`/`.so` ES imports).
 */
#include "oni.h"
#include "../include/oni_plugin.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#ifdef _WIN32
#include <windows.h>
#define dl_handle_t HMODULE
#define dl_sym(h, n) ((void *)GetProcAddress((HMODULE)(h), (n)))
#define dl_close(h) FreeLibrary((HMODULE)(h))
#else
#include <dlfcn.h>
#include <sys/mman.h>
#include <unistd.h>
#define dl_handle_t void *
#define dl_sym(h, n) dlsym((h), (n))
#define dl_close(h) dlclose((h))
#endif

/* ------------------------------------------------------------------ */
/* OniPluginAPI implementation                                          */
/* ------------------------------------------------------------------ */

struct OniArgs {
    int argc;
    JSValueConst *argv;
};

static inline OniVal j2o(JSValue v) {
    OniVal o = { 0, 0 };
    _Static_assert(sizeof(JSValue) <= sizeof(OniVal), "OniVal must fit JSValue");
    memcpy(&o, &v, sizeof(JSValue));
    return o;
}
static inline JSValue o2j(OniVal o) {
    JSValue v;
    memcpy(&v, &o, sizeof(JSValue));
    return v;
}

typedef struct PluginFnBox {
    const OniPluginAPI *api;
    OniPluginFn fn;
} PluginFnBox;

static JSClassID CLS_FFI_LIB, CLS_FFI_CB;

static JSValue plugin_trampoline(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv, int magic, JSValue *func_data) {
    (void)this_val; (void)magic;
    void *ptr = NULL;
    int64_t addr = 0;
    JS_ToInt64(ctx, &addr, func_data[0]);
    ptr = (void *)(uintptr_t)addr;
    PluginFnBox *box = (PluginFnBox *)ptr;
    struct OniArgs args = { argc, argv };
    OniVal res = box->fn(box->api, ctx, &args);
    return o2j(res);
}

static void p_export_fn(void *ctx, OniVal exports, const char *name, OniPluginFn fn, int argc) {
    JSContext *c = (JSContext *)ctx;
    PluginFnBox *box = calloc(1, sizeof *box);
    extern const OniPluginAPI g_oni_plugin_api;
    box->api = &g_oni_plugin_api;
    box->fn = fn;
    JSValue fd = JS_NewInt64(c, (int64_t)(uintptr_t)box);
    JSValue f = JS_NewCFunctionData(c, plugin_trampoline, argc, 0, 1, &fd);
    JS_FreeValue(c, fd);
    JS_SetPropertyStr(c, o2j(exports), name, f);
}
static void p_export_val(void *ctx, OniVal exports, const char *name, OniVal val) {
    JS_SetPropertyStr((JSContext *)ctx, o2j(exports), name, o2j(val));
}
static int p_argc(OniArgs *args) { return args ? args->argc : 0; }
static int32_t p_arg_i32(void *ctx, OniArgs *args, int i) {
    if (!args || i < 0 || i >= args->argc) return 0;
    int32_t v = 0; JS_ToInt32((JSContext *)ctx, &v, args->argv[i]); return v;
}
static int64_t p_arg_i64(void *ctx, OniArgs *args, int i) {
    if (!args || i < 0 || i >= args->argc) return 0;
    int64_t v = 0; JS_ToInt64((JSContext *)ctx, &v, args->argv[i]); return v;
}
static double p_arg_f64(void *ctx, OniArgs *args, int i) {
    if (!args || i < 0 || i >= args->argc) return 0;
    double v = 0; JS_ToFloat64((JSContext *)ctx, &v, args->argv[i]); return v;
}
static bool p_arg_bool(void *ctx, OniArgs *args, int i) {
    if (!args || i < 0 || i >= args->argc) return false;
    return JS_ToBool((JSContext *)ctx, args->argv[i]);
}
static char *p_arg_str(void *ctx, OniArgs *args, int i) {
    if (!args || i < 0 || i >= args->argc) return NULL;
    return (char *)JS_ToCString((JSContext *)ctx, args->argv[i]);
}
static void p_free_str(void *ctx, const char *s) { if (s) JS_FreeCString((JSContext *)ctx, s); }
static const uint8_t *p_arg_bytes(void *ctx, OniArgs *args, int i, size_t *out_len) {
    if (!args || i < 0 || i >= args->argc) { if (out_len) *out_len = 0; return NULL; }
    JSContext *c = (JSContext *)ctx;
    size_t off = 0, blen = 0;
    JSValue ab = JS_GetTypedArrayBuffer(c, args->argv[i], &off, &blen, NULL);
    if (!JS_IsException(ab)) {
        size_t full = 0; uint8_t *p = JS_GetArrayBuffer(c, &full, ab);
        JS_FreeValue(c, ab);
        if (p) { if (out_len) *out_len = blen; return p + off; }
    } else {
        JS_FreeValue(c, JS_GetException(c));
    }
    return JS_GetArrayBuffer(c, out_len, args->argv[i]);
}
static OniVal p_undef(void) { return j2o(JS_UNDEFINED); }
static OniVal p_null(void) { return j2o(JS_NULL); }
static OniVal p_bool(bool b) { return j2o(b ? JS_TRUE : JS_FALSE); }
static OniVal p_i32(void *ctx, int32_t v) { return j2o(JS_NewInt32((JSContext *)ctx, v)); }
static OniVal p_i64(void *ctx, int64_t v) { return j2o(JS_NewInt64((JSContext *)ctx, v)); }
static OniVal p_f64(void *ctx, double v) { return j2o(JS_NewFloat64((JSContext *)ctx, v)); }
static OniVal p_str(void *ctx, const char *s) { return j2o(JS_NewString((JSContext *)ctx, s ? s : "")); }
static OniVal p_bytes(void *ctx, const void *d, size_t len) {
    JSContext *c = (JSContext *)ctx;
    JSValue ab = JS_NewArrayBufferCopy(c, (const uint8_t *)d, len);
    JSValue g = JS_GetGlobalObject(c);
    JSValue u8c = JS_GetPropertyStr(c, g, "Uint8Array");
    JSValue u8 = JS_CallConstructor(c, u8c, 1, &ab);
    JS_FreeValue(c, u8c); JS_FreeValue(c, g); JS_FreeValue(c, ab);
    return j2o(u8);
}
static OniVal p_obj(void *ctx) { return j2o(JS_NewObject((JSContext *)ctx)); }
static void p_obj_set(void *ctx, OniVal obj, const char *k, OniVal val) {
    JS_SetPropertyStr((JSContext *)ctx, o2j(obj), k, o2j(val));
}
static OniVal p_arr(void *ctx) { return j2o(JS_NewArray((JSContext *)ctx)); }
static void p_arr_push(void *ctx, OniVal arr, OniVal val) {
    JSContext *c = (JSContext *)ctx;
    JSValue a = o2j(arr);
    JSValue jl = JS_GetPropertyStr(c, a, "length"); uint32_t len = 0; JS_ToUint32(c, &len, jl); JS_FreeValue(c, jl);
    JS_SetPropertyUint32(c, a, len, o2j(val));
}
static OniVal p_throw(void *ctx, const char *msg) {
    return j2o(JS_ThrowTypeError((JSContext *)ctx, "%s", msg ? msg : "plugin error"));
}

static OniVal p_eval_fn(void *ctx, const char *code, size_t len, const char *file, OniVal arg) {
    JSContext *c = (JSContext *)ctx;
    JSValue fn = JS_Eval(c, code, len, file ? file : "<plugin>", JS_EVAL_TYPE_GLOBAL);
    if (JS_IsException(fn)) return j2o(fn);
    JSValue a = o2j(arg);
    JSValue r = JS_Call(c, fn, JS_UNDEFINED, 1, &a);
    JS_FreeValue(c, fn);
    return j2o(r);
}

const OniPluginAPI g_oni_plugin_api = {
    ONI_PLUGIN_ABI_VERSION,
    p_export_fn, p_export_val,
    p_argc, p_arg_i32, p_arg_i64, p_arg_f64, p_arg_bool, p_arg_str, p_free_str, p_arg_bytes,
    p_undef, p_null, p_bool, p_i32, p_i64, p_f64, p_str, p_bytes, p_obj, p_obj_set, p_arr, p_arr_push, p_throw,
    p_eval_fn
};

static dl_handle_t dl_open_utf8(const char *path) {
#ifdef _WIN32
    int n = MultiByteToWideChar(CP_UTF8, 0, path, -1, NULL, 0);
    wchar_t *w = malloc((size_t)n * sizeof(wchar_t));
    MultiByteToWideChar(CP_UTF8, 0, path, -1, w, n);
    HMODULE h = LoadLibraryW(w);
    free(w);
    return h;
#else
    return dlopen(path, RTLD_NOW | RTLD_LOCAL);
#endif
}

JSValue js_ffi_load_plugin(JSContext *ctx, const char *path) {
    dl_handle_t h = dl_open_utf8(path);
    if (!h) return JS_ThrowReferenceError(ctx, "cannot load native library '%s'", path);
    OniPluginInitFn init = (OniPluginInitFn)dl_sym(h, "oni_plugin_init");
    if (!init) { dl_close(h); return JS_ThrowReferenceError(ctx, "'%s' does not export oni_plugin_init", path); }
    JSValue exports = JS_NewObject(ctx);
    int rc = init(&g_oni_plugin_api, ctx, j2o(exports));
    if (rc != 0) { JS_FreeValue(ctx, exports); return JS_ThrowTypeError(ctx, "oni_plugin_init failed (%d)", rc); }
    return exports;
}

/* ------------------------------------------------------------------ */
/* Dynamic FFI (x86_64 Win64 / SysV)                                    */
/* ------------------------------------------------------------------ */

enum {
    FT_VOID = 0, FT_BOOL, FT_I8, FT_U8, FT_I16, FT_U16,
    FT_I32, FT_U32, FT_I64, FT_U64, FT_F32, FT_F64, FT_PTR, FT_CSTR
};

static int parse_ftype(const char *s) {
    if (!s || !strcmp(s, "void")) return FT_VOID;
    if (!strcmp(s, "bool")) return FT_BOOL;
    if (!strcmp(s, "i8") || !strcmp(s, "int8")) return FT_I8;
    if (!strcmp(s, "u8") || !strcmp(s, "uint8")) return FT_U8;
    if (!strcmp(s, "i16") || !strcmp(s, "int16")) return FT_I16;
    if (!strcmp(s, "u16") || !strcmp(s, "uint16")) return FT_U16;
    if (!strcmp(s, "i32") || !strcmp(s, "int") || !strcmp(s, "int32")) return FT_I32;
    if (!strcmp(s, "u32") || !strcmp(s, "uint") || !strcmp(s, "uint32")) return FT_U32;
    if (!strcmp(s, "i64") || !strcmp(s, "int64")) return FT_I64;
    if (!strcmp(s, "u64") || !strcmp(s, "uint64")) return FT_U64;
    if (!strcmp(s, "f32") || !strcmp(s, "float")) return FT_F32;
    if (!strcmp(s, "f64") || !strcmp(s, "double")) return FT_F64;
    if (!strcmp(s, "ptr") || !strcmp(s, "pointer")) return FT_PTR;
    if (!strcmp(s, "cstring") || !strcmp(s, "str") || !strcmp(s, "char*")) return FT_CSTR;
    return FT_I64;
}

static size_t ftype_size(int t) {
    switch (t) {
    case FT_BOOL: case FT_I8: case FT_U8: return 1;
    case FT_I16: case FT_U16: return 2;
    case FT_I32: case FT_U32: case FT_F32: return 4;
    default: return 8;
    }
}

#define MAX_FFI_ARGS 12

typedef struct FfiSym {
    void *fn;
    int ret_type;
    int nargs;
    int arg_types[MAX_FFI_ARGS];
    struct FfiSym *next;
} FfiSym;

typedef struct FfiLib {
    dl_handle_t h;
    FfiSym *syms;
} FfiLib;

#if defined(_WIN32) && (defined(__x86_64__) || defined(_M_X64))
/* Win64 x86_64 JIT call stub:
 * uint64_t stub(void *fn, uint64_t *args, double *out_xmm)
 * RCX = fn, RDX = args[12], R8 = out_xmm
 */
typedef uint64_t (*Win64CallFn)(void *fn, const uint64_t *args, double *out_xmm);
static Win64CallFn g_win64_call = NULL;

static void ensure_win64_call(void) {
    if (g_win64_call) return;
    static const uint8_t code[] = {
        0x53,                               /* push rbx */
        0x56,                               /* push rsi */
        0x57,                               /* push rdi */
        0x48, 0x83, 0xEC, 0x60,             /* sub rsp, 96 (shadow 32 + 8 stack args = 96; +3 pushes + ret = 16-byte aligned!) */
        0x48, 0x89, 0xC8,                   /* mov rax, rcx (fn) */
        0x48, 0x89, 0xD3,                   /* mov rbx, rdx (args) */
        0x4C, 0x89, 0xC7,                   /* mov rdi, r8 (out_xmm) */
        /* copy stack args [4..11] -> [rsp+32 .. rsp+88] */
        0x48, 0x8B, 0x73, 0x20, 0x48, 0x89, 0x74, 0x24, 0x20, /* mov rsi,[rbx+32]; mov [rsp+32],rsi */
        0x48, 0x8B, 0x73, 0x28, 0x48, 0x89, 0x74, 0x24, 0x28,
        0x48, 0x8B, 0x73, 0x30, 0x48, 0x89, 0x74, 0x24, 0x30,
        0x48, 0x8B, 0x73, 0x38, 0x48, 0x89, 0x74, 0x24, 0x38,
        0x48, 0x8B, 0x73, 0x40, 0x48, 0x89, 0x74, 0x24, 0x40,
        0x48, 0x8B, 0x73, 0x48, 0x48, 0x89, 0x74, 0x24, 0x48,
        0x48, 0x8B, 0x73, 0x50, 0x48, 0x89, 0x74, 0x24, 0x50,
        0x48, 0x8B, 0x73, 0x58, 0x48, 0x89, 0x74, 0x24, 0x58,
        /* load reg args [0..3] into rcx/rdx/r8/r9 AND xmm0..xmm3 */
        0x48, 0x8B, 0x0B,                   /* mov rcx, [rbx+0] */
        0x48, 0x8B, 0x53, 0x08,             /* mov rdx, [rbx+8] */
        0x4C, 0x8B, 0x43, 0x10,             /* mov r8,  [rbx+16] */
        0x4C, 0x8B, 0x4B, 0x18,             /* mov r9,  [rbx+24] */
        0x66, 0x48, 0x0F, 0x6E, 0xC1,       /* movq xmm0, rcx */
        0x66, 0x48, 0x0F, 0x6E, 0xCA,       /* movq xmm1, rdx */
        0x66, 0x49, 0x0F, 0x6E, 0xD0,       /* movq xmm2, r8 */
        0x66, 0x49, 0x0F, 0x6E, 0xD9,       /* movq xmm3, r9 */
        0xFF, 0xD0,                         /* call rax */
        0xF2, 0x0F, 0x11, 0x07,             /* movsd [rdi], xmm0 */
        0x48, 0x83, 0xC4, 0x60,             /* add rsp, 96 */
        0x5F, 0x5E, 0x5B,                   /* pop rdi; pop rsi; pop rbx */
        0xC3                                /* ret */
    };
    void *mem = VirtualAlloc(NULL, sizeof code, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    memcpy(mem, code, sizeof code);
    g_win64_call = (Win64CallFn)mem;
}
#endif

static JSValue ffi_sym_call(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv, int magic, JSValue *func_data) {
    (void)this_val; (void)magic;
    int64_t addr = 0; JS_ToInt64(ctx, &addr, func_data[0]);
    FfiSym *sym = (FfiSym *)(uintptr_t)addr;
    uint64_t args[MAX_FFI_ARGS] = { 0 };
    const char *cstrs[MAX_FFI_ARGS] = { 0 };

    for (int i = 0; i < sym->nargs && i < argc; i++) {
        int tp = sym->arg_types[i];
        if (tp == FT_F64) {
            double d = 0; JS_ToFloat64(ctx, &d, argv[i]);
            memcpy(&args[i], &d, 8);
        } else if (tp == FT_F32) {
            double d = 0; JS_ToFloat64(ctx, &d, argv[i]);
            float f = (float)d;
            memcpy(&args[i], &f, 4);
        } else if (tp == FT_CSTR) {
            if (JS_IsNull(argv[i]) || JS_IsUndefined(argv[i])) args[i] = 0;
            else { cstrs[i] = JS_ToCString(ctx, argv[i]); args[i] = (uint64_t)(uintptr_t)cstrs[i]; }
        } else if (tp == FT_PTR) {
            if (JS_IsNull(argv[i]) || JS_IsUndefined(argv[i])) args[i] = 0;
            else if (JS_IsNumber(argv[i])) { int64_t p = 0; JS_ToInt64(ctx, &p, argv[i]); args[i] = (uint64_t)p; }
            else {
                size_t off = 0, blen = 0;
                JSValue ab = JS_GetTypedArrayBuffer(ctx, argv[i], &off, &blen, NULL);
                if (!JS_IsException(ab)) {
                    size_t full = 0; uint8_t *p = JS_GetArrayBuffer(ctx, &full, ab);
                    JS_FreeValue(ctx, ab);
                    args[i] = (uint64_t)(uintptr_t)(p ? p + off : NULL);
                } else {
                    JS_FreeValue(ctx, JS_GetException(ctx));
                    size_t full = 0; uint8_t *p = JS_GetArrayBuffer(ctx, &full, argv[i]);
                    args[i] = (uint64_t)(uintptr_t)p;
                }
            }
        } else {
            int64_t v = 0; JS_ToInt64(ctx, &v, argv[i]);
            args[i] = (uint64_t)v;
        }
    }

    uint64_t ri = 0; double rd = 0;
#if defined(_WIN32) && (defined(__x86_64__) || defined(_M_X64))
    ensure_win64_call();
    ri = g_win64_call(sym->fn, args, &rd);
#endif

    for (int i = 0; i < MAX_FFI_ARGS; i++) if (cstrs[i]) JS_FreeCString(ctx, cstrs[i]);

    switch (sym->ret_type) {
    case FT_VOID: return JS_UNDEFINED;
    case FT_BOOL: return JS_NewBool(ctx, (ri & 0xFF) != 0);
    case FT_I8:   return JS_NewInt32(ctx, (int8_t)ri);
    case FT_U8:   return JS_NewUint32(ctx, (uint8_t)ri);
    case FT_I16:  return JS_NewInt32(ctx, (int16_t)ri);
    case FT_U16:  return JS_NewUint32(ctx, (uint16_t)ri);
    case FT_I32:  return JS_NewInt32(ctx, (int32_t)ri);
    case FT_U32:  return JS_NewUint32(ctx, (uint32_t)ri);
    case FT_I64:  return JS_NewInt64(ctx, (int64_t)ri);
    case FT_U64:  return JS_NewFloat64(ctx, (double)ri);
    case FT_PTR:  return JS_NewInt64(ctx, (int64_t)ri);
    case FT_F32:  { float f; memcpy(&f, &rd, 4); return JS_NewFloat64(ctx, (double)f); }
    case FT_F64:  return JS_NewFloat64(ctx, rd);
    case FT_CSTR: return ri ? JS_NewString(ctx, (const char *)(uintptr_t)ri) : JS_NULL;
    default:      return JS_UNDEFINED;
    }
}

static void fin_ffi_lib(JSRuntime *rt, JSValue v) {
    (void)rt; FfiLib *l = JS_GetOpaque(v, CLS_FFI_LIB);
    if (!l) return;
    FfiSym *s = l->syms;
    while (s) { FfiSym *nx = s->next; free(s); s = nx; }
    if (l->h) dl_close(l->h);
    free(l);
}

static JSValue f_dlopen(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    const char *path = JS_ToCString(ctx, argv[0]); if (!path) return JS_EXCEPTION;
    dl_handle_t h = dl_open_utf8(path);
    if (!h) { JSValue e = JS_ThrowReferenceError(ctx, "dlopen failed for '%s'", path); JS_FreeCString(ctx, path); return e; }
    JS_FreeCString(ctx, path);
    FfiLib *lib = calloc(1, sizeof *lib);
    lib->h = h;
    JSValue out = JS_NewObjectClass(ctx, CLS_FFI_LIB);
    JS_SetOpaque(out, lib);

    if (argc > 1 && JS_IsObject(argv[1])) {
        JSPropertyEnum *props = NULL; uint32_t plen = 0;
        if (JS_GetOwnPropertyNames(ctx, &props, &plen, argv[1], JS_GPN_STRING_MASK | JS_GPN_ENUM_ONLY) == 0) {
            for (uint32_t i = 0; i < plen; i++) {
                const char *sname = JS_AtomToCString(ctx, props[i].atom);
                JSValue spec = JS_GetProperty(ctx, argv[1], props[i].atom);
                void *fn = dl_sym(h, sname);
                if (fn && JS_IsObject(spec)) {
                    FfiSym *sym = calloc(1, sizeof *sym);
                    sym->fn = fn;
                    JSValue retv = JS_GetPropertyStr(ctx, spec, "returns");
                    const char *rs = JS_IsString(retv) ? JS_ToCString(ctx, retv) : "void";
                    sym->ret_type = parse_ftype(rs);
                    if (JS_IsString(retv)) JS_FreeCString(ctx, rs);
                    JS_FreeValue(ctx, retv);

                    JSValue argsv = JS_GetPropertyStr(ctx, spec, "args");
                    if (JS_IsArray(argsv)) {
                        JSValue jl = JS_GetPropertyStr(ctx, argsv, "length"); uint32_t al = 0; JS_ToUint32(ctx, &al, jl); JS_FreeValue(ctx, jl);
                        if (al > MAX_FFI_ARGS) al = MAX_FFI_ARGS;
                        sym->nargs = (int)al;
                        for (uint32_t j = 0; j < al; j++) {
                            JSValue av = JS_GetPropertyUint32(ctx, argsv, j);
                            const char *as = JS_ToCString(ctx, av);
                            sym->arg_types[j] = parse_ftype(as);
                            JS_FreeCString(ctx, as); JS_FreeValue(ctx, av);
                        }
                    }
                    JS_FreeValue(ctx, argsv);
                    sym->next = lib->syms; lib->syms = sym;

                    JSValue fd = JS_NewInt64(ctx, (int64_t)(uintptr_t)sym);
                    JSValue jfn = JS_NewCFunctionData(ctx, ffi_sym_call, sym->nargs, 0, 1, &fd);
                    JS_FreeValue(ctx, fd);
                    JS_SetPropertyStr(ctx, out, sname, jfn);
                }
                JS_FreeValue(ctx, spec);
                if (sname) JS_FreeCString(ctx, sname);
                JS_FreeAtom(ctx, props[i].atom);
            }
            js_free(ctx, props);
        }
    }
    return out;
}

/* ------------------------------------------------------------------ */
/* Native Callbacks (JS fn -> C function pointer)                       */
/* ------------------------------------------------------------------ */

typedef struct FfiCb {
    JSContext *ctx;
    JSValue fn;
    int ret_type;
    int nargs;
    int arg_types[MAX_FFI_ARGS];
    void *code;
    size_t code_sz;
} FfiCb;

static uint64_t cb_dispatch(FfiCb *cb, const uint64_t *raw) {
    JSValue jargs[MAX_FFI_ARGS];
    for (int i = 0; i < cb->nargs; i++) {
        int tp = cb->arg_types[i];
        if (tp == FT_I32) jargs[i] = JS_NewInt32(cb->ctx, (int32_t)raw[i]);
        else if (tp == FT_U32) jargs[i] = JS_NewUint32(cb->ctx, (uint32_t)raw[i]);
        else if (tp == FT_F64) { double d; memcpy(&d, &raw[i], 8); jargs[i] = JS_NewFloat64(cb->ctx, d); }
        else if (tp == FT_CSTR) jargs[i] = raw[i] ? JS_NewString(cb->ctx, (const char *)(uintptr_t)raw[i]) : JS_NULL;
        else jargs[i] = JS_NewInt64(cb->ctx, (int64_t)raw[i]);
    }
    JSValue r = JS_Call(cb->ctx, cb->fn, JS_UNDEFINED, cb->nargs, jargs);
    for (int i = 0; i < cb->nargs; i++) JS_FreeValue(cb->ctx, jargs[i]);
    uint64_t ret = 0;
    if (JS_IsException(r)) oni_report_exception(cb->ctx);
    else {
        if (cb->ret_type == FT_F64) { double d = 0; JS_ToFloat64(cb->ctx, &d, r); memcpy(&ret, &d, 8); }
        else if (cb->ret_type != FT_VOID) { int64_t v = 0; JS_ToInt64(cb->ctx, &v, r); ret = (uint64_t)v; }
        JS_FreeValue(cb->ctx, r);
    }
    return ret;
}

static void fin_ffi_cb(JSRuntime *rt, JSValue v) {
    (void)rt; FfiCb *cb = JS_GetOpaque(v, CLS_FFI_CB);
    if (!cb) return;
    if (cb->ctx) JS_FreeValue(cb->ctx, cb->fn);
#ifdef _WIN32
    if (cb->code) VirtualFree(cb->code, 0, MEM_RELEASE);
#endif
    free(cb);
}

static JSValue f_callback(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    FfiCb *cb = calloc(1, sizeof *cb);
    cb->ctx = ctx; cb->fn = JS_DupValue(ctx, argv[1]);
    JSValue retv = JS_GetPropertyStr(ctx, argv[0], "returns");
    const char *rs = JS_IsString(retv) ? JS_ToCString(ctx, retv) : "i32";
    cb->ret_type = parse_ftype(rs);
    if (JS_IsString(retv)) JS_FreeCString(ctx, rs);
    JS_FreeValue(ctx, retv);

    JSValue argsv = JS_GetPropertyStr(ctx, argv[0], "args");
    if (JS_IsArray(argsv)) {
        JSValue jl = JS_GetPropertyStr(ctx, argsv, "length"); uint32_t al = 0; JS_ToUint32(ctx, &al, jl); JS_FreeValue(ctx, jl);
        if (al > 4) al = 4; /* register args 0..3 */
        cb->nargs = (int)al;
        for (uint32_t j = 0; j < al; j++) {
            JSValue av = JS_GetPropertyUint32(ctx, argsv, j);
            const char *as = JS_ToCString(ctx, av);
            cb->arg_types[j] = parse_ftype(as);
            JS_FreeCString(ctx, as); JS_FreeValue(ctx, av);
        }
    }
    JS_FreeValue(ctx, argsv);

#if defined(_WIN32) && (defined(__x86_64__) || defined(_M_X64))
    /* Win64 callback trampoline:
     * sub rsp, 72 (32 shadow + 32 raw[4] + 8 align)
     * mov [rsp+32], rcx; mov [rsp+40], rdx; mov [rsp+48], r8; mov [rsp+56], r9
     * movabs rcx, cb_ptr
     * lea rdx, [rsp+32]
     * movabs rax, cb_dispatch_ptr
     * call rax
     * add rsp, 72
     * ret
     */
    uint8_t stub[64]; size_t p = 0;
    uint8_t pre[] = { 0x48, 0x83, 0xEC, 0x48, 0x48, 0x89, 0x4C, 0x24, 0x20, 0x48, 0x89, 0x54, 0x24, 0x28, 0x4C, 0x89, 0x44, 0x24, 0x30, 0x4C, 0x89, 0x4C, 0x24, 0x38 };
    memcpy(stub + p, pre, sizeof pre); p += sizeof pre;
    stub[p++] = 0x48; stub[p++] = 0xB9; uint64_t ucb = (uint64_t)(uintptr_t)cb; memcpy(stub + p, &ucb, 8); p += 8; /* movabs rcx, cb */
    uint8_t lea[] = { 0x48, 0x8D, 0x54, 0x24, 0x20 }; memcpy(stub + p, lea, sizeof lea); p += sizeof lea; /* lea rdx, [rsp+32] */
    stub[p++] = 0x48; stub[p++] = 0xB8; uint64_t ufn = (uint64_t)(uintptr_t)cb_dispatch; memcpy(stub + p, &ufn, 8); p += 8; /* movabs rax, cb_dispatch */
    uint8_t post[] = { 0xFF, 0xD0, 0x48, 0x83, 0xC4, 0x48, 0xC3 };
    memcpy(stub + p, post, sizeof post); p += sizeof post;
    cb->code_sz = p;
    cb->code = VirtualAlloc(NULL, p, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    memcpy(cb->code, stub, p);
#endif

    JSValue obj = JS_NewObjectClass(ctx, CLS_FFI_CB);
    JS_SetOpaque(obj, cb);
    JS_SetPropertyStr(ctx, obj, "ptr", JS_NewInt64(ctx, (int64_t)(uintptr_t)cb->code));
    return obj;
}

/* ------------------------------------------------------------------ */
/* Memory / Pointer Helpers & On-the-fly C/C++ Compiler                 */
/* ------------------------------------------------------------------ */

static JSValue f_alloc(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    int64_t sz = 0; JS_ToInt64(ctx, &sz, argv[0]);
    void *p = sz > 0 ? calloc(1, (size_t)sz) : NULL;
    return JS_NewInt64(ctx, (int64_t)(uintptr_t)p);
}
static JSValue f_free(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    int64_t p = 0; JS_ToInt64(ctx, &p, argv[0]); free((void *)(uintptr_t)p); return JS_UNDEFINED;
}
static JSValue f_ptr(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    size_t off = 0, blen = 0;
    JSValue ab = JS_GetTypedArrayBuffer(ctx, argv[0], &off, &blen, NULL);
    if (!JS_IsException(ab)) {
        size_t full = 0; uint8_t *p = JS_GetArrayBuffer(ctx, &full, ab); JS_FreeValue(ctx, ab);
        return JS_NewInt64(ctx, (int64_t)(uintptr_t)(p ? p + off : NULL));
    }
    JS_FreeValue(ctx, JS_GetException(ctx));
    size_t full = 0; uint8_t *p = JS_GetArrayBuffer(ctx, &full, argv[0]);
    return JS_NewInt64(ctx, (int64_t)(uintptr_t)p);
}
static JSValue f_read_cstr(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    int64_t p = 0; JS_ToInt64(ctx, &p, argv[0]);
    return p ? JS_NewString(ctx, (const char *)(uintptr_t)p) : JS_NULL;
}
static JSValue f_read_i32(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    int64_t p = 0, off = 0; JS_ToInt64(ctx, &p, argv[0]); if (argc > 1) JS_ToInt64(ctx, &off, argv[1]);
    return JS_NewInt32(ctx, *(int32_t *)((uint8_t *)(uintptr_t)p + off));
}
static JSValue f_write_i32(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    int64_t p = 0, off = 0; int32_t v = 0;
    JS_ToInt64(ctx, &p, argv[0]); JS_ToInt32(ctx, &v, argv[1]); if (argc > 2) JS_ToInt64(ctx, &off, argv[2]);
    *(int32_t *)((uint8_t *)(uintptr_t)p + off) = v; return JS_UNDEFINED;
}
static JSValue f_read_f64(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    int64_t p = 0, off = 0; JS_ToInt64(ctx, &p, argv[0]); if (argc > 1) JS_ToInt64(ctx, &off, argv[1]);
    return JS_NewFloat64(ctx, *(double *)((uint8_t *)(uintptr_t)p + off));
}
static JSValue f_write_f64(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    int64_t p = 0, off = 0; double v = 0;
    JS_ToInt64(ctx, &p, argv[0]); JS_ToFloat64(ctx, &v, argv[1]); if (argc > 2) JS_ToInt64(ctx, &off, argv[2]);
    *(double *)((uint8_t *)(uintptr_t)p + off) = v; return JS_UNDEFINED;
}
static JSValue f_sizeof(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    const char *s = JS_ToCString(ctx, argv[0]);
    size_t sz = ftype_size(parse_ftype(s)); JS_FreeCString(ctx, s);
    return JS_NewUint32(ctx, (uint32_t)sz);
}
static JSValue f_load_plugin(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    const char *p = JS_ToCString(ctx, argv[0]); if (!p) return JS_EXCEPTION;
    JSValue r = js_ffi_load_plugin(ctx, p); JS_FreeCString(ctx, p); return r;
}

static JSValue f_compile(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    JSValueConst o = argv[0];
    JSValue srcv = JS_GetPropertyStr(ctx, o, "source");
    JSValue cppv = JS_GetPropertyStr(ctx, o, "cpp");
    JSValue outv = JS_GetPropertyStr(ctx, o, "out");
    JSValue symv = JS_GetPropertyStr(ctx, o, "symbols");
    bool is_cpp = JS_ToBool(ctx, cppv);
    static int cid = 1;
    char tmp[512], src_path[512], dll_path[512];
#ifdef _WIN32
    GetTempPathA(sizeof tmp, tmp);
    const char *ext = ".dll";
#else
    strcpy(tmp, "/tmp/");
    const char *ext = ".so";
#endif
    snprintf(src_path, sizeof src_path, "%sonijs_nat_%d.%s", tmp, cid, is_cpp ? "cpp" : "c");
    if (JS_IsString(outv)) {
        const char *os = JS_ToCString(ctx, outv); snprintf(dll_path, sizeof dll_path, "%s", os); JS_FreeCString(ctx, os);
    } else {
        snprintf(dll_path, sizeof dll_path, "%sonijs_nat_%d%s", tmp, cid, ext);
    }
    cid++;

    if (JS_IsString(srcv)) {
        size_t slen = 0; const char *sc = JS_ToCStringLen(ctx, &slen, srcv);
        FILE *f = fopen(src_path, "wb");
        if (f) { fwrite(sc, 1, slen, f); fclose(f); }
        JS_FreeCString(ctx, sc);
    }
    char cmd[2048];
    const char *cc = is_cpp ? "g++" : "gcc";
    snprintf(cmd, sizeof cmd, "%s -shared -O2 -Iinclude \"%s\" -o \"%s\"", cc, src_path, dll_path);
    int rc = system(cmd);
    JS_FreeValue(ctx, srcv); JS_FreeValue(ctx, cppv); JS_FreeValue(ctx, outv);
    if (rc != 0) { JS_FreeValue(ctx, symv); return JS_ThrowTypeError(ctx, "native compile failed (exit %d)", rc); }

    JSValue res;
    if (JS_IsObject(symv)) {
        JSValue a[2] = { JS_NewString(ctx, dll_path), symv };
        res = f_dlopen(ctx, t, 2, a);
        JS_FreeValue(ctx, a[0]);
    } else {
        res = js_ffi_load_plugin(ctx, dll_path);
    }
    JS_FreeValue(ctx, symv);
    return res;
}

static JSClassDef def_ffi_lib = { "FfiLib", .finalizer = fin_ffi_lib };
static JSClassDef def_ffi_cb = { "FfiCallback", .finalizer = fin_ffi_cb };

static const JSCFunctionListEntry ffi_funcs[] = {
    JS_CFUNC_DEF("dlopen", 2, f_dlopen),
    JS_CFUNC_DEF("loadPlugin", 1, f_load_plugin),
    JS_CFUNC_DEF("compile", 1, f_compile),
    JS_CFUNC_DEF("callback", 2, f_callback),
    JS_CFUNC_DEF("alloc", 1, f_alloc),
    JS_CFUNC_DEF("free", 1, f_free),
    JS_CFUNC_DEF("ptr", 1, f_ptr),
    JS_CFUNC_DEF("readCString", 1, f_read_cstr),
    JS_CFUNC_DEF("readI32", 2, f_read_i32),
    JS_CFUNC_DEF("writeI32", 3, f_write_i32),
    JS_CFUNC_DEF("readF64", 2, f_read_f64),
    JS_CFUNC_DEF("writeF64", 3, f_write_f64),
    JS_CFUNC_DEF("sizeof", 1, f_sizeof),
    JS_PROP_INT64_DEF("NULL", 0, JS_PROP_C_W_E),
};

void js_ffi_init(JSContext *ctx, JSValue global) {
    JSRuntime *rt = JS_GetRuntime(ctx);
    JS_NewClassID(rt, &CLS_FFI_LIB); JS_NewClass(rt, CLS_FFI_LIB, &def_ffi_lib);
    JS_NewClassID(rt, &CLS_FFI_CB); JS_NewClass(rt, CLS_FFI_CB, &def_ffi_cb);
    JSValue o = JS_NewObject(ctx);
    JS_SetPropertyFunctionList(ctx, o, ffi_funcs, sizeof ffi_funcs / sizeof ffi_funcs[0]);
    JS_SetPropertyStr(ctx, global, "__oniFfi", o);
}
