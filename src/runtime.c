#include "oni.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#ifdef _WIN32
#include <direct.h>
#define getcwd _getcwd
#else
#include <unistd.h>
#endif
#include <sys/stat.h>

OniRuntime *g_oni;

/* ================================================================== */
/* helpers                                                              */
/* ================================================================== */

static uint8_t *read_file(const char *path, size_t *len) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    if (n < 0) { fclose(f); return NULL; }
    uint8_t *b = malloc((size_t)n + 1);
    if (!b || fread(b, 1, (size_t)n, f) != (size_t)n) { free(b); fclose(f); return NULL; }
    b[n] = 0; fclose(f);
    *len = (size_t)n;
    return b;
}

/* bytes of ArrayBuffer / TypedArray / DataView. Pointer valid while the object lives. */
static uint8_t *get_bytes(JSContext *ctx, JSValueConst v, size_t *len) {
    size_t off, blen, bpe;
    JSValue ab = JS_GetTypedArrayBuffer(ctx, v, &off, &blen, &bpe);
    if (!JS_IsException(ab)) {
        size_t sz; uint8_t *p = JS_GetArrayBuffer(ctx, &sz, ab);
        JS_FreeValue(ctx, ab);
        if (!p) return NULL;
        *len = blen; return p + off;
    }
    JS_FreeValue(ctx, JS_GetException(ctx));
    return JS_GetArrayBuffer(ctx, len, v);
}

void oni_report_exception(JSContext *ctx) {
    JSValue ex = JS_GetException(ctx);
    const char *s = NULL;
    JSValue stack = JS_UNDEFINED;
    bool is_err = JS_IsError(ex);
    if (is_err) stack = JS_GetPropertyStr(ctx, ex, "stack");
    if (is_err && !JS_IsUndefined(stack)) {
        const char *m = JS_ToCString(ctx, ex), *st = JS_ToCString(ctx, stack);
        fprintf(stderr, "Uncaught %s\n%s", m ? m : "Error", st ? st : "");
        JS_FreeCString(ctx, m); JS_FreeCString(ctx, st);
    } else {
        s = JS_ToCString(ctx, ex);
        fprintf(stderr, "Uncaught %s\n", s ? s : "(exception)");
        JS_FreeCString(ctx, s);
    }
    JS_FreeValue(ctx, stack); JS_FreeValue(ctx, ex);
    fflush(stderr);
}

static void fatal_js_error(OniRuntime *o) {
    oni_report_exception(o->ctx);
    o->exit_code = 1; o->quit = true;
}

static void drain_jobs(OniRuntime *o) {
    JSContext *c;
    for (;;) {
        int r = JS_ExecutePendingJob(o->rt, &c);
        if (r == 0) break;
        if (r < 0) { fatal_js_error(o); break; }
    }
}

/* ================================================================== */
/* timers / rAF                                                         */
/* ================================================================== */

static double now_ms(void) { return plat_now_ms(); }

static void timer_insert(OniRuntime *o, Timer *t) {
    Timer **p = &o->timers;
    while (*p && (*p)->due <= t->due) p = &(*p)->next;
    t->next = *p; *p = t;
}
static void timer_free(JSContext *ctx, Timer *t) {
    JS_FreeValue(ctx, t->cb);
    for (int i = 0; i < t->nargs; i++) JS_FreeValue(ctx, t->args[i]);
    free(t->args); free(t);
}

static JSValue js_set_timer(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv, int magic) {
    OniRuntime *o = g_oni;
    if (argc < 1 || !JS_IsFunction(ctx, argv[0])) return JS_ThrowTypeError(ctx, "callback must be a function");
    double delay = 0;
    if (argc > 1) { if (JS_ToFloat64(ctx, &delay, argv[1])) return JS_EXCEPTION; }
    if (!(delay >= 0) || !isfinite(delay)) delay = 0;
    if (magic == 1 && delay < 1) delay = 1;
    Timer *t = calloc(1, sizeof *t);
    t->id = ++o->next_timer_id;
    t->due = now_ms() + delay;
    t->interval = magic == 1 ? delay : -1;
    t->cb = JS_DupValue(ctx, argv[0]);
    if (argc > 2) {
        t->nargs = argc - 2; t->args = malloc(sizeof(JSValue) * t->nargs);
        for (int i = 0; i < t->nargs; i++) t->args[i] = JS_DupValue(ctx, argv[2 + i]);
    }
    timer_insert(o, t);
    return JS_NewInt32(ctx, t->id);
}

static JSValue js_clear_timer(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    OniRuntime *o = g_oni; int32_t id;
    if (argc < 1 || JS_ToInt32(ctx, &id, argv[0])) { JS_FreeValue(ctx, JS_GetException(ctx)); return JS_UNDEFINED; }
    for (Timer **p = &o->timers; *p; p = &(*p)->next)
        if ((*p)->id == id) { Timer *t = *p; *p = t->next; timer_free(ctx, t); break; }
    return JS_UNDEFINED;
}

static void run_timers(OniRuntime *o, double now) {
    while (o->timers && o->timers->due <= now && !o->quit) {
        Timer *t = o->timers; o->timers = t->next;
        JSValue ret;
        if (t->interval >= 0) {
            /* keep it in the list (re-armed) while the callback runs */
            Timer *copy = calloc(1, sizeof *copy);
            *copy = *t; copy->cb = JS_DupValue(o->ctx, t->cb);
            copy->args = t->nargs ? malloc(sizeof(JSValue) * t->nargs) : NULL;
            for (int i = 0; i < t->nargs; i++) copy->args[i] = JS_DupValue(o->ctx, t->args[i]);
            copy->due = now + t->interval;
            if (copy->due < now_ms()) copy->due = now_ms();
            timer_insert(o, copy);
        }
        ret = JS_Call(o->ctx, t->cb, JS_UNDEFINED, t->nargs, t->args);
        if (JS_IsException(ret)) fatal_js_error(o); else JS_FreeValue(o->ctx, ret);
        timer_free(o->ctx, t);
        drain_jobs(o);
    }
}

static JSValue js_raf(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    OniRuntime *o = g_oni;
    if (argc < 1 || !JS_IsFunction(ctx, argv[0])) return JS_ThrowTypeError(ctx, "callback must be a function");
    Raf *r = calloc(1, sizeof *r);
    r->id = ++o->next_raf_id; r->cb = JS_DupValue(ctx, argv[0]);
    if (o->raf_tail) o->raf_tail->next = r; else o->raf_head = r;
    o->raf_tail = r;
    return JS_NewInt32(ctx, r->id);
}
static JSValue js_caf(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    OniRuntime *o = g_oni; int32_t id;
    if (argc < 1 || JS_ToInt32(ctx, &id, argv[0])) { JS_FreeValue(ctx, JS_GetException(ctx)); return JS_UNDEFINED; }
    Raf *prev = NULL;
    for (Raf *r = o->raf_head; r; prev = r, r = r->next)
        if (r->id == id) {
            if (prev) prev->next = r->next; else o->raf_head = r->next;
            if (o->raf_tail == r) o->raf_tail = prev;
            JS_FreeValue(ctx, r->cb); free(r); break;
        }
    return JS_UNDEFINED;
}

static void run_frame(OniRuntime *o, double now) {
    Raf *list = o->raf_head;
    o->raf_head = o->raf_tail = NULL;
    JSValue ts = JS_NewFloat64(o->ctx, now - o->t0);
    while (list) {
        Raf *r = list; list = r->next;
        if (!o->quit) {
            JSValue ret = JS_Call(o->ctx, r->cb, JS_UNDEFINED, 1, &ts);
            if (JS_IsException(ret)) fatal_js_error(o); else JS_FreeValue(o->ctx, ret);
            drain_jobs(o);
        }
        JS_FreeValue(o->ctx, r->cb); free(r);
    }
    JS_FreeValue(o->ctx, ts);
}

/* ================================================================== */
/* window / present                                                     */
/* ================================================================== */

void oni_ensure_window(OniRuntime *o) {
    if (o->window_open || o->headless || !o->screen) return;
    if (plat_create_window(o->title, o->screen->pm->w, o->screen->pm->h, true)) o->window_open = true;
}
void oni_resize_window(OniRuntime *o, int w, int h) {
    if (o->window_open) plat_set_size(w, h);
}

static void present_if_dirty(OniRuntime *o) {
    CanvasData *s = o->screen;
    if (!s || !o->window_open) return;
    Pixmap *pm = s->pm;
    if (irect_empty(pm->dirty)) return;
    size_t n = (size_t)pm->w * pm->h;
    if (n > o->present_cap) { o->present_cap = n; o->present_buf = realloc(o->present_buf, n * 4); }
    IRect d = irect_isect(pm->dirty, (IRect){ 0, 0, pm->w, pm->h });
    /* composite over opaque white (what a browser shows behind a transparent canvas) */
    for (int y = d.y0; y < d.y1; y++) {
        const uint32_t *src = pm->px + (size_t)y * pm->w; uint32_t *dst = o->present_buf + (size_t)y * pm->w;
        if (s->opaque) { for (int x = d.x0; x < d.x1; x++) dst[x] = src[x] | 0xFF000000u; continue; }
        for (int x = d.x0; x < d.x1; x++) {
            uint32_t p = src[x], inv = 255 - (p >> 24);
            if (inv == 0) { dst[x] = p; continue; }
            uint32_t rb = (p & 0x00FF00FFu) + inv * 0x00010001u, g = ((p >> 8) & 255) + inv;
            if ((rb & 0xFFFF) > 255) rb = (rb & 0xFFFF0000u) | 255;
            if ((rb >> 16) > 255) rb = (rb & 0xFFFFu) | (255u << 16);
            if (g > 255) g = 255;
            dst[x] = rb | (g << 8) | 0xFF000000u;
        }
    }
    plat_present(o->present_buf, pm->w, pm->h, d.x0, d.y0, d.x1, d.y1);
    pixmap_clear_dirty(pm);
}

/* ================================================================== */
/* input events -> JS                                                   */
/* ================================================================== */

static void dispatch_event(OniRuntime *o, const OniEvent *e) {
    JSContext *ctx = o->ctx;
    JSValue g = JS_GetGlobalObject(ctx);
    JSValue fn = JS_GetPropertyStr(ctx, g, "__oniDispatch");
    if (JS_IsFunction(ctx, fn)) {
        static const char *names[] = { "", "quit", "mousedown", "mouseup", "mousemove", "wheel", "keydown", "keyup",
                                       "text", "resize", "focus", "blur", "touchstart", "touchmove", "touchend",
                                       "minimize", "maximize", "restore", "move", "mouseenter", "mouseleave", "dropfile", "droptext" };
        JSValue ev = JS_NewObject(ctx);
        JS_SetPropertyStr(ctx, ev, "type", JS_NewString(ctx, names[e->type]));
        JS_SetPropertyStr(ctx, ev, "x", JS_NewFloat64(ctx, e->x));
        JS_SetPropertyStr(ctx, ev, "y", JS_NewFloat64(ctx, e->y));
        JS_SetPropertyStr(ctx, ev, "dx", JS_NewFloat64(ctx, e->dx));
        JS_SetPropertyStr(ctx, ev, "dy", JS_NewFloat64(ctx, e->dy));
        JS_SetPropertyStr(ctx, ev, "button", JS_NewInt32(ctx, e->button));
        JS_SetPropertyStr(ctx, ev, "buttons", JS_NewInt32(ctx, e->buttons));
        JS_SetPropertyStr(ctx, ev, "mods", JS_NewInt32(ctx, e->mods));
        JS_SetPropertyStr(ctx, ev, "repeat", JS_NewBool(ctx, e->repeat));
        JS_SetPropertyStr(ctx, ev, "key", JS_NewString(ctx, e->key));
        JS_SetPropertyStr(ctx, ev, "code", JS_NewString(ctx, e->code));
        JS_SetPropertyStr(ctx, ev, "text", JS_NewString(ctx, e->text));
        JS_SetPropertyStr(ctx, ev, "w", JS_NewInt32(ctx, e->w));
        JS_SetPropertyStr(ctx, ev, "h", JS_NewInt32(ctx, e->h));
        JS_SetPropertyStr(ctx, ev, "id", JS_NewInt32(ctx, e->touch_id));
        if (e->drop[0]) JS_SetPropertyStr(ctx, ev, "drop", JS_NewString(ctx, e->drop));
        JSValue r = JS_Call(ctx, fn, JS_UNDEFINED, 1, &ev);
        if (JS_IsException(r)) fatal_js_error(o); else JS_FreeValue(ctx, r);
        JS_FreeValue(ctx, ev);
    }
    JS_FreeValue(ctx, fn); JS_FreeValue(ctx, g);
}

/* ================================================================== */
/* main loop                                                            */
/* ================================================================== */

int oni_run_loop(OniRuntime *o) {
    for (;;) {
        drain_jobs(o);
        if (o->quit) break;
        double now = now_ms();
        run_timers(o, now);
        drain_jobs(o);
        if (o->quit) break;
        now = now_ms();
        if (o->raf_head && now >= o->last_frame + o->frame_ms - 0.25) {
            o->last_frame = now;
            run_frame(o, now);
            o->frames_run++;
            if (o->max_frames > 0 && o->frames_run >= o->max_frames) o->quit = true;
        }
        present_if_dirty(o);
        if (js_win32_has_windows()) {
            js_win32_pump_messages();
            drain_jobs(o);
        }
        if (js_net_has_active()) {
            js_net_poll(0);
            drain_jobs(o);
        }
        if (o->quit) break;
        if (!o->raf_head && !o->timers && !o->window_open && !js_win32_has_windows() && !js_net_has_active()) break;

        now = now_ms();
        double wait = -1;
        if (o->raf_head) { wait = o->last_frame + o->frame_ms - now; if (wait < 0) wait = 0; }
        if (o->timers) { double w = o->timers->due - now; if (w < 0) w = 0; if (wait < 0 || w < wait) wait = w; }
        if ((js_win32_has_windows() || js_net_has_active()) && (wait < 0 || wait > 10)) wait = 10;
        if (o->window_open) {
            OniEvent ev; int to = wait < 0 ? -1 : (int)ceil(wait);
            while (plat_poll_event(&ev, to)) {
                to = 0;
                if (ev.type == EV_QUIT) { o->quit = true; break; }
                dispatch_event(o, &ev);
                drain_jobs(o);
                if (o->quit) break;
            }
        } else if (wait > 0) plat_sleep_ms(wait);
    }
    return o->exit_code;
}

/* ================================================================== */
/* modules                                                              */
/* ================================================================== */

static bool is_drive_abs(const char *p) {
    return p && ((p[0] >= 'A' && p[0] <= 'Z') || (p[0] >= 'a' && p[0] <= 'z')) && p[1] == ':' && (p[2] == '/' || p[2] == '\\');
}

static bool is_abs_path(const char *p) {
    if (!p || !p[0]) return false;
    if (p[0] == '/' || p[0] == '\\') return true;
    return is_drive_abs(p);
}

static void normalize_slashes(char *s) {
    for (; *s; s++) if (*s == '\\') *s = '/';
}

static char *path_normalize(const char *base, const char *name) {
    char *buf = malloc(strlen(base) + strlen(name) + 4);
    if (is_abs_path(name)) strcpy(buf, name);
    else {
        strcpy(buf, base);
        normalize_slashes(buf);
        char *slash = strrchr(buf, '/');
        if (slash) slash[1] = 0; else buf[0] = 0;
        strcat(buf, name);
    }
    normalize_slashes(buf);
    /* collapse "." and ".." */
    char *out = malloc(strlen(buf) + 2); size_t on = 0;
    bool leading_slash = buf[0] == '/';
    bool has_drive = ((buf[0] >= 'A' && buf[0] <= 'Z') || (buf[0] >= 'a' && buf[0] <= 'z')) && buf[1] == ':' && buf[2] == '/';
    bool abs = leading_slash || has_drive;
    char **segs = malloc(sizeof(char *) * (strlen(buf) + 2)); int ns = 0;
    for (char *p = buf;; ) {
        char *e = strchr(p, '/');
        if (e) *e = 0;
        if (!strcmp(p, "") || !strcmp(p, ".")) { }
        else if (!strcmp(p, "..")) { if (ns > (has_drive ? 1 : 0) && strcmp(segs[ns - 1], "..")) ns--; else if (!abs) segs[ns++] = p; }
        else segs[ns++] = p;
        if (!e) break;
        p = e + 1;
    }
    if (leading_slash) out[on++] = '/';
    for (int i = 0; i < ns; i++) { size_t l = strlen(segs[i]); memcpy(out + on, segs[i], l); on += l; if (i + 1 < ns) out[on++] = '/'; }
    out[on] = 0;
    free(segs); free(buf);
    return out;
}

static bool is_builtin_mod(const char *name, const char **out_key) {
    if (!strncmp(name, "node:", 5)) name += 5;
    static const char *mods[] = {
        "canvas", "win32", "sdl", "http", "https", "net", "dgram", "dns", "socket", "ws",
        "fs", "fs/promises", "os", "path", "oni", "ffi"
    };
    for (size_t i = 0; i < sizeof mods / sizeof mods[0]; i++) {
        if (!strcmp(name, mods[i])) { if (out_key) *out_key = mods[i]; return true; }
    }
    return false;
}

static char *module_normalize(JSContext *ctx, const char *base, const char *name, void *opaque) {
    if (is_builtin_mod(name, NULL)) return js_strdup(ctx, name);
    if (name[0] == '/' && !is_drive_abs(name)) {
        char cwd[4096];
        if (getcwd(cwd, sizeof cwd)) {
            size_t l = strlen(cwd);
            snprintf(cwd + l, sizeof cwd - l, "%s", name);
            char *n = path_normalize("/", cwd);
            char *r = js_strdup(ctx, n); free(n);
            return r;
        }
    }
    if (name[0] == '.' || is_drive_abs(name)) {
        char *n = path_normalize(base, name);
        char *r = js_strdup(ctx, n); free(n);
        return r;
    }
    /* bare relative path like "lib/script.js": try relative to base, else CWD */
    char *rel = path_normalize(base, name);
    FILE *f = fopen(rel, "rb");
    if (f) { fclose(f); char *r = js_strdup(ctx, rel); free(rel); return r; }
    free(rel);
    char cwd[4096];
    if (getcwd(cwd, sizeof cwd)) {
        size_t l = strlen(cwd);
        snprintf(cwd + l, sizeof cwd - l, "/%s", name);
        char *n = path_normalize("/", cwd);
        char *r = js_strdup(ctx, n); free(n);
        return r;
    }
    return js_strdup(ctx, name);
}

static bool is_valid_js_ident(const char *s) {
    if (!s || !s[0]) return false;
    if (!((s[0] >= 'a' && s[0] <= 'z') || (s[0] >= 'A' && s[0] <= 'Z') || s[0] == '_' || s[0] == '$')) return false;
    for (size_t i = 1; s[i]; i++) {
        char c = s[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '$')) return false;
    }
    static const char *kw[] = {
        "default", "delete", "in", "export", "import", "class", "function", "return", "switch", "case",
        "break", "continue", "for", "while", "do", "if", "else", "try", "catch", "finally", "throw",
        "new", "typeof", "void", "with", "yield", "await", "const", "let", "var", "true", "false",
        "null", "this", "super", "enum", "implements", "interface", "package", "private", "protected",
        "public", "static", "debugger", "extends", "instanceof", "eval", "arguments"
    };
    for (size_t i = 0; i < sizeof kw / sizeof kw[0]; i++) if (!strcmp(s, kw[i])) return false;
    return true;
}

static JSModuleDef *build_obj_module(JSContext *ctx, const char *name, const char *reg_key, JSValueConst mod) {
    size_t cap = 4096, len = 0;
    char *code = malloc(cap);
    len += (size_t)snprintf(code, cap, "const m = globalThis.__oniModules['");
    for (const char *p = reg_key; *p; p++) {
        if (len + 8 >= cap) { cap *= 2; code = realloc(code, cap); }
        if (*p == '\\' || *p == '\'') code[len++] = '\\';
        code[len++] = *p;
    }
    len += (size_t)snprintf(code + len, cap - len, "'];\nexport default m;\n");
    JSPropertyEnum *props = NULL; uint32_t plen = 0;
    if (JS_IsObject(mod) && JS_GetOwnPropertyNames(ctx, &props, &plen, mod, JS_GPN_STRING_MASK) == 0) {
        for (uint32_t i = 0; i < plen; i++) {
            const char *k = JS_AtomToCString(ctx, props[i].atom);
            if (k && is_valid_js_ident(k)) {
                size_t need = strlen(k) * 2 + 32;
                while (len + need >= cap) { cap *= 2; code = realloc(code, cap); }
                len += (size_t)snprintf(code + len, cap - len, "export const %s = m.%s;\n", k, k);
            }
            if (k) JS_FreeCString(ctx, k);
            JS_FreeAtom(ctx, props[i].atom);
        }
        js_free(ctx, props);
    }
    JSValue func = JS_Eval(ctx, code, len, name, JS_EVAL_TYPE_MODULE | JS_EVAL_FLAG_COMPILE_ONLY);
    free(code);
    if (JS_IsException(func)) return NULL;
    JSModuleDef *m = JS_VALUE_GET_PTR(func);
    JS_FreeValue(ctx, func);
    return m;
}

static JSModuleDef *module_loader(JSContext *ctx, const char *name, void *opaque, JSValueConst attrs) {
    const char *bmod = NULL;
    if (is_builtin_mod(name, &bmod)) {
        JSValue g = JS_GetGlobalObject(ctx);
        JSValue reg = JS_GetPropertyStr(ctx, g, "__oniModules");
        JSValue mod = JS_GetPropertyStr(ctx, reg, bmod);
        JS_FreeValue(ctx, reg); JS_FreeValue(ctx, g);
        if (JS_IsUndefined(mod) || JS_IsNull(mod)) {
            JS_FreeValue(ctx, mod);
            JS_ThrowReferenceError(ctx, "module '%s' is not available on this platform", name);
            return NULL;
        }
        JSModuleDef *m = build_obj_module(ctx, name, bmod, mod);
        JS_FreeValue(ctx, mod);
        return m;
    }
    size_t nl = strlen(name);
    if ((nl > 4 && !strcmp(name + nl - 4, ".dll")) || (nl > 3 && !strcmp(name + nl - 3, ".so")) || (nl > 6 && !strcmp(name + nl - 6, ".dylib"))) {
        JSValue mod = js_ffi_load_plugin(ctx, name);
        if (JS_IsException(mod)) return NULL;
        JSValue g = JS_GetGlobalObject(ctx);
        JSValue reg = JS_GetPropertyStr(ctx, g, "__oniModules");
        JS_SetPropertyStr(ctx, reg, name, JS_DupValue(ctx, mod));
        JS_FreeValue(ctx, reg); JS_FreeValue(ctx, g);
        JSModuleDef *m = build_obj_module(ctx, name, name, mod);
        JS_FreeValue(ctx, mod);
        return m;
    }
    size_t len;
    uint8_t *src = read_file(name, &len);
    if (!src) { JS_ThrowReferenceError(ctx, "could not load module '%s'", name); return NULL; }
    JSValue func;
    if (nl > 5 && !strcmp(name + nl - 5, ".json")) {
        const char *pre = "export default ";
        char *t = malloc(len + strlen(pre) + 1);
        strcpy(t, pre); memcpy(t + strlen(pre), src, len); t[len + strlen(pre)] = 0;
        func = JS_Eval(ctx, t, len + strlen(pre), name, JS_EVAL_TYPE_MODULE | JS_EVAL_FLAG_COMPILE_ONLY);
        free(t);
    } else func = JS_Eval(ctx, (char *)src, len, name, JS_EVAL_TYPE_MODULE | JS_EVAL_FLAG_COMPILE_ONLY);
    free(src);
    if (JS_IsException(func)) return NULL;
    JSModuleDef *m = JS_VALUE_GET_PTR(func);
    JSValue meta = JS_GetImportMeta(ctx, m);
    if (!JS_IsException(meta)) {
        char url[1100]; snprintf(url, sizeof url, "file://%s", name);
        JS_DefinePropertyValueStr(ctx, meta, "url", JS_NewString(ctx, url), JS_PROP_C_W_E);
        JS_DefinePropertyValueStr(ctx, meta, "filename", JS_NewString(ctx, name), JS_PROP_C_W_E);
        char *dir = strdup(name); char *s = strrchr(dir, '/'); if (s) *s = 0;
        JS_DefinePropertyValueStr(ctx, meta, "dirname", JS_NewString(ctx, dir), JS_PROP_C_W_E);
        free(dir);
        JS_DefinePropertyValueStr(ctx, meta, "main", JS_FALSE, JS_PROP_C_W_E);
    }
    JS_FreeValue(ctx, meta);
    JS_FreeValue(ctx, func);
    return m;
}

/* Decide whether an entry file is an ES module: .mjs, or an import/export statement at the start of a line. */
static bool looks_like_module(const char *s, size_t n) {
    bool bol = true;
    for (size_t i = 0; i < n; i++) {
        char c = s[i];
        if (c == '\n') { bol = true; continue; }
        if (bol && (c == ' ' || c == '\t' || c == '\r')) continue;
        if (bol) {
            if (n - i > 7 && !strncmp(s + i, "import", 6) && (s[i + 6] == ' ' || s[i + 6] == '{' || s[i + 6] == '*' || s[i + 6] == '"' || s[i + 6] == '\'')) return true;
            if (n - i > 7 && !strncmp(s + i, "export", 6) && (s[i + 6] == ' ' || s[i + 6] == '{' || s[i + 6] == '*')) return true;
            if (n - i > 11 && !strncmp(s + i, "import.meta", 11)) return true;
        }
        bol = false;
    }
    return false;
}

static void rejection_tracker(JSContext *ctx, JSValueConst promise, JSValueConst reason, bool handled, void *opaque) {
    if (handled) return;
    OniRuntime *o = g_oni;
    if (o->exit_code && o->quit) return; /* already reporting a fatal error */
    const char *msg = JS_ToCString(ctx, reason);
    fprintf(stderr, "Uncaught%s %s\n", o->evaluating_main ? "" : " (in promise)", msg ? msg : "(unknown)");
    JS_FreeCString(ctx, msg);
    if (JS_IsError(reason)) {
        JSValue st = JS_GetPropertyStr(ctx, reason, "stack");
        const char *s = JS_IsUndefined(st) ? NULL : JS_ToCString(ctx, st);
        if (s) fputs(s, stderr);
        JS_FreeCString(ctx, s); JS_FreeValue(ctx, st);
    }
    o->exit_code = 1; o->quit = true;
}

/* ================================================================== */
/* __oni native helpers                                                 */
/* ================================================================== */

static JSValue n_print(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    const char *s = JS_ToCString(ctx, argv[0]);
    if (!s) return JS_EXCEPTION;
    int err = argc > 1 && JS_ToBool(ctx, argv[1]);
    FILE *f = err ? stderr : stdout;
    fputs(s, f); fputc('\n', f);
    if (err) fflush(f);
    JS_FreeCString(ctx, s);
    return JS_UNDEFINED;
}
static JSValue n_now(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { return JS_NewFloat64(ctx, now_ms() - g_oni->t0); }
static JSValue n_exit(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    int32_t c = 0; if (argc > 0) JS_ToInt32(ctx, &c, argv[0]);
    g_oni->exit_code = c; g_oni->quit = true;
    return JS_UNDEFINED;
}
static JSValue n_cwd(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    char b[4096]; if (!getcwd(b, sizeof b)) b[0] = 0;
    return JS_NewString(ctx, b);
}
static JSValue n_read_file(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    const char *p = JS_ToCString(ctx, argv[0]); if (!p) return JS_EXCEPTION;
    size_t n; uint8_t *d = read_file(p, &n);
    if (!d) { JSValue e = JS_ThrowReferenceError(ctx, "ENOENT: cannot read '%s'", p); JS_FreeCString(ctx, p); return e; }
    JS_FreeCString(ctx, p);
    JSValue ab = JS_NewArrayBufferCopy(ctx, d, n);
    free(d);
    return ab;
}
static JSValue n_write_file(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    const char *p = JS_ToCString(ctx, argv[0]); if (!p) return JS_EXCEPTION;
    size_t n = 0; const uint8_t *d = NULL; const char *str = NULL;
    if (JS_IsString(argv[1])) { str = JS_ToCStringLen(ctx, &n, argv[1]); d = (const uint8_t *)str; }
    else d = get_bytes(ctx, argv[1], &n);
    if (!d && n) { JS_FreeCString(ctx, p); return JS_ThrowTypeError(ctx, "data must be string or buffer"); }
    FILE *f = fopen(p, "wb");
    if (!f) { JSValue e = JS_ThrowReferenceError(ctx, "cannot write '%s'", p); JS_FreeCString(ctx, p); if (str) JS_FreeCString(ctx, str); return e; }
    if (n) fwrite(d, 1, n, f);
    fclose(f);
    JS_FreeCString(ctx, p); if (str) JS_FreeCString(ctx, str);
    return JS_UNDEFINED;
}
static JSValue n_exists(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    const char *p = JS_ToCString(ctx, argv[0]); if (!p) return JS_EXCEPTION;
    struct stat st; bool ok = stat(p, &st) == 0;
    JS_FreeCString(ctx, p);
    return JS_NewBool(ctx, ok);
}
static JSValue n_b64enc(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    size_t n; uint8_t *d = get_bytes(ctx, argv[0], &n);
    if (!d && n) return JS_ThrowTypeError(ctx, "buffer expected");
    char *s = oni_base64_encode(d, n);
    JSValue r = JS_NewString(ctx, s); free(s); return r;
}
static JSValue n_b64dec(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    size_t n; const char *s = JS_ToCStringLen(ctx, &n, argv[0]); if (!s) return JS_EXCEPTION;
    size_t out; uint8_t *d = oni_base64_decode(s, n, &out);
    JS_FreeCString(ctx, s);
    JSValue r = JS_NewArrayBufferCopy(ctx, d, out); free(d); return r;
}
static JSValue n_utf8enc(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    size_t n; const char *s = JS_ToCStringLen(ctx, &n, argv[0]); if (!s) return JS_EXCEPTION;
    JSValue r = JS_NewArrayBufferCopy(ctx, (const uint8_t *)s, n); JS_FreeCString(ctx, s); return r;
}
static JSValue n_utf8dec(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    size_t n; uint8_t *d = get_bytes(ctx, argv[0], &n);
    if (!d && n) return JS_ThrowTypeError(ctx, "buffer expected");
    return JS_NewStringLen(ctx, (const char *)d, n);
}
static JSValue n_screen(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    OniRuntime *o = g_oni;
    if (JS_IsUndefined(o->screen_obj)) {
        o->screen_obj = js_canvas_new(ctx, o->init_w, o->init_h, true);
        o->screen = js_canvas_data(o->screen_obj);
    }
    return JS_DupValue(ctx, o->screen_obj);
}
static JSValue n_set_title(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    const char *s = JS_ToCString(ctx, argv[0]); if (!s) return JS_EXCEPTION;
    plat_set_title(s); g_oni->title = strdup(s);
    JS_FreeCString(ctx, s); return JS_UNDEFINED;
}
static JSValue n_info(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    JSValue r = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, r, "platform", JS_NewString(ctx, plat_name()));
    JS_SetPropertyStr(ctx, r, "headless", JS_NewBool(ctx, g_oni->headless));
    JS_SetPropertyStr(ctx, r, "version", JS_NewString(ctx, ONI_VERSION));
    JS_SetPropertyStr(ctx, r, "quickjs", JS_NewString(ctx, JS_GetVersion()));
#if defined(_WIN32)
    JS_SetPropertyStr(ctx, r, "os", JS_NewString(ctx, "win32"));
#elif defined(__APPLE__)
    JS_SetPropertyStr(ctx, r, "os", JS_NewString(ctx, "darwin"));
#elif defined(__ANDROID__)
    JS_SetPropertyStr(ctx, r, "os", JS_NewString(ctx, "android"));
#else
    JS_SetPropertyStr(ctx, r, "os", JS_NewString(ctx, "linux"));
#endif
#if defined(__x86_64__) || defined(_M_X64)
    JS_SetPropertyStr(ctx, r, "arch", JS_NewString(ctx, "x64"));
#elif defined(__aarch64__) || defined(_M_ARM64)
    JS_SetPropertyStr(ctx, r, "arch", JS_NewString(ctx, "arm64"));
#elif defined(__arm__)
    JS_SetPropertyStr(ctx, r, "arch", JS_NewString(ctx, "arm"));
#else
    JS_SetPropertyStr(ctx, r, "arch", JS_NewString(ctx, "unknown"));
#endif
    return r;
}

static JSValue n_set_fullscreen(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { plat_set_fullscreen(JS_ToBool(ctx, argv[0])); return JS_UNDEFINED; }
static JSValue n_is_fullscreen(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { return JS_NewBool(ctx, plat_is_fullscreen()); }
static JSValue n_set_bordered(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { plat_set_bordered(JS_ToBool(ctx, argv[0])); return JS_UNDEFINED; }
static JSValue n_set_resizable(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { plat_set_resizable(JS_ToBool(ctx, argv[0])); return JS_UNDEFINED; }
static JSValue n_set_always_on_top(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { plat_set_always_on_top(JS_ToBool(ctx, argv[0])); return JS_UNDEFINED; }
static JSValue n_set_position(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    int32_t x = 0, y = 0; JS_ToInt32(ctx, &x, argv[0]); JS_ToInt32(ctx, &y, argv[1]);
    plat_set_position(x, y); return JS_UNDEFINED;
}
static JSValue n_get_position(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    int x = 0, y = 0; plat_get_position(&x, &y);
    JSValue o = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, o, "x", JS_NewInt32(ctx, x));
    JS_SetPropertyStr(ctx, o, "y", JS_NewInt32(ctx, y));
    return o;
}
static JSValue n_resize_win(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    int32_t w = 800, h = 600; JS_ToInt32(ctx, &w, argv[0]); JS_ToInt32(ctx, &h, argv[1]);
    plat_set_size(w, h); return JS_UNDEFINED;
}
static JSValue n_set_min_size(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    int32_t w = 0, h = 0; JS_ToInt32(ctx, &w, argv[0]); JS_ToInt32(ctx, &h, argv[1]);
    plat_set_min_size(w, h); return JS_UNDEFINED;
}
static JSValue n_set_max_size(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    int32_t w = 0, h = 0; JS_ToInt32(ctx, &w, argv[0]); JS_ToInt32(ctx, &h, argv[1]);
    plat_set_max_size(w, h); return JS_UNDEFINED;
}
static JSValue n_set_opacity(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    double op = 1.0; JS_ToFloat64(ctx, &op, argv[0]);
    plat_set_opacity((float)op); return JS_UNDEFINED;
}
static JSValue n_minimize(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { plat_minimize(); return JS_UNDEFINED; }
static JSValue n_maximize(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { plat_maximize(); return JS_UNDEFINED; }
static JSValue n_restore(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { plat_restore(); return JS_UNDEFINED; }
static JSValue n_show_win(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { plat_show(); return JS_UNDEFINED; }
static JSValue n_hide_win(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { plat_hide(); return JS_UNDEFINED; }
static JSValue n_focus_win(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { plat_raise(); return JS_UNDEFINED; }
static JSValue n_set_vsync(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    int32_t v = 1; JS_ToInt32(ctx, &v, argv[0]); plat_set_vsync(v); return JS_UNDEFINED;
}
static JSValue n_set_cursor_vis(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { plat_set_cursor_visible(JS_ToBool(ctx, argv[0])); return JS_UNDEFINED; }
static JSValue n_set_cursor(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    const char *s = JS_ToCString(ctx, argv[0]); if (!s) return JS_EXCEPTION;
    plat_set_cursor_type(s); JS_FreeCString(ctx, s); return JS_UNDEFINED;
}
static JSValue n_set_rel_mouse(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { plat_set_relative_mouse(JS_ToBool(ctx, argv[0])); return JS_UNDEFINED; }
static JSValue n_get_clip(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    char *s = plat_get_clipboard();
    JSValue v = JS_NewString(ctx, s ? s : "");
    free(s); return v;
}
static JSValue n_set_clip(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    const char *s = JS_ToCString(ctx, argv[0]); if (!s) return JS_EXCEPTION;
    plat_set_clipboard(s); JS_FreeCString(ctx, s); return JS_UNDEFINED;
}
static JSValue n_get_scale(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { return JS_NewFloat64(ctx, plat_get_display_scale()); }
static JSValue n_eval_script(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    size_t len = 0;
    const char *code = JS_ToCStringLen(ctx, &len, argv[0]);
    if (!code) return JS_EXCEPTION;
    const char *fname = argc > 1 && !JS_IsUndefined(argv[1]) ? JS_ToCString(ctx, argv[1]) : "<eval>";
    JSValue res = JS_Eval(ctx, code, len, fname ? fname : "<eval>", JS_EVAL_TYPE_GLOBAL);
    JS_FreeCString(ctx, code);
    if (argc > 1 && !JS_IsUndefined(argv[1])) JS_FreeCString(ctx, fname);
    return res;
}

static const JSCFunctionListEntry native_funcs[] = {
    JS_CFUNC_DEF("print", 2, n_print), JS_CFUNC_DEF("now", 0, n_now), JS_CFUNC_DEF("exit", 1, n_exit),
    JS_CFUNC_DEF("cwd", 0, n_cwd), JS_CFUNC_DEF("readFile", 1, n_read_file), JS_CFUNC_DEF("writeFile", 2, n_write_file),
    JS_CFUNC_DEF("exists", 1, n_exists), JS_CFUNC_DEF("base64Encode", 1, n_b64enc), JS_CFUNC_DEF("base64Decode", 1, n_b64dec),
    JS_CFUNC_DEF("utf8Encode", 1, n_utf8enc), JS_CFUNC_DEF("utf8Decode", 1, n_utf8dec),
    JS_CFUNC_DEF("screenCanvas", 0, n_screen), JS_CFUNC_DEF("setTitle", 1, n_set_title), JS_CFUNC_DEF("info", 0, n_info),
    JS_CFUNC_DEF("setFullscreen", 1, n_set_fullscreen), JS_CFUNC_DEF("isFullscreen", 0, n_is_fullscreen),
    JS_CFUNC_DEF("setBordered", 1, n_set_bordered), JS_CFUNC_DEF("setResizable", 1, n_set_resizable),
    JS_CFUNC_DEF("setAlwaysOnTop", 1, n_set_always_on_top), JS_CFUNC_DEF("setPosition", 2, n_set_position),
    JS_CFUNC_DEF("getPosition", 0, n_get_position), JS_CFUNC_DEF("resizeWindow", 2, n_resize_win),
    JS_CFUNC_DEF("setMinSize", 2, n_set_min_size), JS_CFUNC_DEF("setMaxSize", 2, n_set_max_size),
    JS_CFUNC_DEF("setOpacity", 1, n_set_opacity), JS_CFUNC_DEF("minimize", 0, n_minimize),
    JS_CFUNC_DEF("maximize", 0, n_maximize), JS_CFUNC_DEF("restore", 0, n_restore),
    JS_CFUNC_DEF("showWindow", 0, n_show_win), JS_CFUNC_DEF("hideWindow", 0, n_hide_win),
    JS_CFUNC_DEF("focusWindow", 0, n_focus_win), JS_CFUNC_DEF("setVsync", 1, n_set_vsync),
    JS_CFUNC_DEF("setCursorVisible", 1, n_set_cursor_vis), JS_CFUNC_DEF("setCursor", 1, n_set_cursor),
    JS_CFUNC_DEF("setRelativeMouse", 1, n_set_rel_mouse), JS_CFUNC_DEF("getClipboard", 0, n_get_clip),
    JS_CFUNC_DEF("setClipboard", 1, n_set_clip), JS_CFUNC_DEF("getDisplayScale", 0, n_get_scale),
    JS_CFUNC_DEF("evalScript", 2, n_eval_script),
};

/* ================================================================== */
/* lifecycle                                                            */
/* ================================================================== */

OniRuntime *oni_new(void) {
    OniRuntime *o = calloc(1, sizeof *o);
    g_oni = o;
    o->rt = JS_NewRuntime();
    JS_SetMaxStackSize(o->rt, 8 * 1024 * 1024);
    o->ctx = JS_NewContext(o->rt);
    o->screen_obj = JS_UNDEFINED;
    o->frame_ms = 1000.0 / 60.0;
    o->init_w = 800; o->init_h = 600; o->title = "OniJS";
    o->t0 = plat_now_ms();
    JS_SetModuleLoaderFunc2(o->rt, module_normalize, module_loader, NULL, NULL);
    JS_SetHostPromiseRejectionTracker(o->rt, rejection_tracker, NULL);
    return o;
}

static void install_globals(OniRuntime *o) {
    JSContext *ctx = o->ctx;
    JSValue g = JS_GetGlobalObject(ctx);
    JSValue n = JS_NewObject(ctx);
    JS_SetPropertyFunctionList(ctx, n, native_funcs, sizeof native_funcs / sizeof native_funcs[0]);
    JS_SetPropertyStr(ctx, g, "__oni", n);
    JS_SetPropertyStr(ctx, g, "setTimeout", JS_NewCFunctionMagic(ctx, (JSCFunctionMagic *)js_set_timer, "setTimeout", 2, JS_CFUNC_generic_magic, 0));
    JS_SetPropertyStr(ctx, g, "setInterval", JS_NewCFunctionMagic(ctx, (JSCFunctionMagic *)js_set_timer, "setInterval", 2, JS_CFUNC_generic_magic, 1));
    JS_SetPropertyStr(ctx, g, "clearTimeout", JS_NewCFunction(ctx, js_clear_timer, "clearTimeout", 1));
    JS_SetPropertyStr(ctx, g, "clearInterval", JS_NewCFunction(ctx, js_clear_timer, "clearInterval", 1));
    JS_SetPropertyStr(ctx, g, "requestAnimationFrame", JS_NewCFunction(ctx, js_raf, "requestAnimationFrame", 1));
    JS_SetPropertyStr(ctx, g, "cancelAnimationFrame", JS_NewCFunction(ctx, js_caf, "cancelAnimationFrame", 1));
    js_canvas_init(ctx, g);
    js_sdl_init(ctx, g);
    js_win32_init(ctx, g);
    js_net_init(ctx, g);
    js_fs_os_init(ctx, g);
    js_ffi_init(ctx, g);
    JS_FreeValue(ctx, g);
}

int oni_run_file(OniRuntime *o, const char *path) {
    JSContext *ctx = o->ctx;
    install_globals(o);

    /* bootstrap */
    JSValue r = JS_Eval(ctx, (const char *)oni_bootstrap_js, oni_bootstrap_js_len, "oni:bootstrap", JS_EVAL_TYPE_GLOBAL);
    if (JS_IsException(r)) { oni_report_exception(ctx); return 1; }
    JS_FreeValue(ctx, r);

    /* process.argv */
    {
        JSValue g = JS_GetGlobalObject(ctx);
        JSValue proc = JS_GetPropertyStr(ctx, g, "process");
        JSValue argv = JS_NewArray(ctx);
        uint32_t i = 0;
        JS_SetPropertyUint32(ctx, argv, i++, JS_NewString(ctx, "oni"));
        char abs[4096];
        if (is_abs_path(path) || !getcwd(abs, sizeof abs)) snprintf(abs, sizeof abs, "%s", path);
        else { size_t l = strlen(abs); snprintf(abs + l, sizeof abs - l, "/%s", path); }
        char *norm = path_normalize("/", abs);
        JS_SetPropertyUint32(ctx, argv, i++, JS_NewString(ctx, norm));
        for (int k = 0; k < o->script_argc; k++) JS_SetPropertyUint32(ctx, argv, i++, JS_NewString(ctx, o->script_argv[k]));
        JS_SetPropertyStr(ctx, proc, "argv", argv);
        JS_FreeValue(ctx, proc); JS_FreeValue(ctx, g);
        free(norm);
    }

    size_t len;
    uint8_t *src = read_file(path, &len);
    if (!src) { fprintf(stderr, "oni: cannot read '%s'\n", path); return 1; }
    if (len > 2 && src[0] == '#' && src[1] == '!') { src[0] = '/'; src[1] = '/'; }
    char abs[4096];
    if (!is_abs_path(path) && getcwd(abs, sizeof abs)) { size_t l = strlen(abs); snprintf(abs + l, sizeof abs - l, "/%s", path); }
    else snprintf(abs, sizeof abs, "%s", path);
    char *fname = path_normalize("/", abs);

    size_t pl = strlen(path);
    bool is_mod = (pl > 4 && !strcmp(path + pl - 4, ".mjs")) || looks_like_module((const char *)src, len);
    JSValue res;
    o->evaluating_main = true;
    if (is_mod) {
        JSValue func = JS_Eval(ctx, (const char *)src, len, fname, JS_EVAL_TYPE_MODULE | JS_EVAL_FLAG_COMPILE_ONLY);
        if (JS_IsException(func)) res = func;
        else {
            JSValue meta = JS_GetImportMeta(ctx, JS_VALUE_GET_PTR(func));
            if (!JS_IsException(meta)) {
                char url[4200]; snprintf(url, sizeof url, "file://%s", fname);
                JS_DefinePropertyValueStr(ctx, meta, "url", JS_NewString(ctx, url), JS_PROP_C_W_E);
                JS_DefinePropertyValueStr(ctx, meta, "filename", JS_NewString(ctx, fname), JS_PROP_C_W_E);
                char *dir = strdup(fname); char *sl = strrchr(dir, '/'); if (sl) *sl = 0;
                JS_DefinePropertyValueStr(ctx, meta, "dirname", JS_NewString(ctx, dir), JS_PROP_C_W_E);
                free(dir);
                JS_DefinePropertyValueStr(ctx, meta, "main", JS_TRUE, JS_PROP_C_W_E);
            }
            JS_FreeValue(ctx, meta);
            res = JS_EvalFunction(ctx, func);
        }
    } else res = JS_Eval(ctx, (const char *)src, len, fname, JS_EVAL_TYPE_GLOBAL);
    o->evaluating_main = false;
    free(src);
    int rc = 0;
    if (JS_IsException(res)) { oni_report_exception(ctx); rc = 1; }
    else {
        /* A module evaluates to a promise; a failure inside it triggers the rejection tracker. */
        JS_FreeValue(ctx, res);
    }
    free(fname);
    if (rc) return rc;
    rc = oni_run_loop(o);
    /* fire 'exit' hooks */
    {
        JSValue g = JS_GetGlobalObject(ctx);
        JSValue f = JS_GetPropertyStr(ctx, g, "__oniExit");
        if (JS_IsFunction(ctx, f)) {
            JSValue a = JS_NewInt32(ctx, o->exit_code ? o->exit_code : rc);
            JSValue rr = JS_Call(ctx, f, JS_UNDEFINED, 1, &a);
            int32_t fc = 0; if (!JS_IsException(rr)) JS_ToInt32(ctx, &fc, rr); else JS_FreeValue(ctx, JS_GetException(ctx));
            if (fc && !o->exit_code) o->exit_code = fc;
            JS_FreeValue(ctx, rr); JS_FreeValue(ctx, a);
        }
        JS_FreeValue(ctx, f); JS_FreeValue(ctx, g);
        drain_jobs(o);
    }
    if (o->screenshot && o->screen) {
        if (!oni_save_png(o->screen->pm, o->screenshot)) fprintf(stderr, "oni: could not write %s\n", o->screenshot);
    }
    return o->exit_code ? o->exit_code : rc;
}

void oni_free(OniRuntime *o) {
    /* free pending timers / raf */
    while (o->timers) { Timer *t = o->timers; o->timers = t->next; timer_free(o->ctx, t); }
    while (o->raf_head) { Raf *r = o->raf_head; o->raf_head = r->next; JS_FreeValue(o->ctx, r->cb); free(r); }
    JS_FreeValue(o->ctx, o->screen_obj);
    free(o->present_buf);
    js_win32_shutdown(o->ctx);
    js_net_shutdown(o->ctx);
    js_canvas_shutdown(o->ctx);
    js_sdl_shutdown(o->ctx);
    /* Skip JS_FreeRuntime teardown checks on exit for speed; the OS reclaims memory. */
    JS_FreeContext(o->ctx);
    JS_FreeRuntime(o->rt);
    free(o);
}
