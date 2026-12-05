/*
 * JS-side SDL3 library (`sdl.*` global namespace).
 * Provides core SDL3 video, window, renderer, texture, surface, event,
 * keyboard, mouse, cursor, clipboard, gamepad, audio, and utility functions.
 */
#include "oni.h"
#include <stdlib.h>
#include <string.h>

#ifdef ONI_WITH_SDL
#include <SDL3/SDL.h>

static JSClassID CLS_SDL_WIN, CLS_SDL_REN, CLS_SDL_TEX, CLS_SDL_SURF, CLS_SDL_CUR, CLS_SDL_GP, CLS_SDL_ASTREAM;

typedef struct { SDL_Window *p; bool owned; } SdlWin;
typedef struct { SDL_Renderer *p; bool owned; } SdlRen;
typedef struct { SDL_Texture *p; } SdlTex;
typedef struct { SDL_Surface *p; } SdlSurf;
typedef struct { SDL_Cursor *p; } SdlCur;
typedef struct { SDL_Gamepad *p; } SdlGp;
typedef struct { SDL_AudioStream *p; } SdlAStream;

static void fin_win(JSRuntime *rt, JSValue v) {
    (void)rt; SdlWin *w = JS_GetOpaque(v, CLS_SDL_WIN);
    if (w) { if (w->owned && w->p) SDL_DestroyWindow(w->p); free(w); }
}
static void fin_ren(JSRuntime *rt, JSValue v) {
    (void)rt; SdlRen *r = JS_GetOpaque(v, CLS_SDL_REN);
    if (r) { if (r->owned && r->p) SDL_DestroyRenderer(r->p); free(r); }
}
static void fin_tex(JSRuntime *rt, JSValue v) {
    (void)rt; SdlTex *t = JS_GetOpaque(v, CLS_SDL_TEX);
    if (t) { if (t->p) SDL_DestroyTexture(t->p); free(t); }
}
static void fin_surf(JSRuntime *rt, JSValue v) {
    (void)rt; SdlSurf *s = JS_GetOpaque(v, CLS_SDL_SURF);
    if (s) { if (s->p) SDL_DestroySurface(s->p); free(s); }
}
static void fin_cur(JSRuntime *rt, JSValue v) {
    (void)rt; SdlCur *c = JS_GetOpaque(v, CLS_SDL_CUR);
    if (c) { if (c->p) SDL_DestroyCursor(c->p); free(c); }
}
static void fin_gp(JSRuntime *rt, JSValue v) {
    (void)rt; SdlGp *g = JS_GetOpaque(v, CLS_SDL_GP);
    if (g) { if (g->p) SDL_CloseGamepad(g->p); free(g); }
}
static void fin_astream(JSRuntime *rt, JSValue v) {
    (void)rt; SdlAStream *a = JS_GetOpaque(v, CLS_SDL_ASTREAM);
    if (a) { if (a->p) SDL_DestroyAudioStream(a->p); free(a); }
}

static JSClassDef def_win = { "SDL_Window", .finalizer = fin_win };
static JSClassDef def_ren = { "SDL_Renderer", .finalizer = fin_ren };
static JSClassDef def_tex = { "SDL_Texture", .finalizer = fin_tex };
static JSClassDef def_surf = { "SDL_Surface", .finalizer = fin_surf };
static JSClassDef def_cur = { "SDL_Cursor", .finalizer = fin_cur };
static JSClassDef def_gp = { "SDL_Gamepad", .finalizer = fin_gp };
static JSClassDef def_astream = { "SDL_AudioStream", .finalizer = fin_astream };

static JSValue wrap_win(JSContext *ctx, SDL_Window *p, bool owned) {
    if (!p) return JS_NULL;
    JSValue o = JS_NewObjectClass(ctx, CLS_SDL_WIN);
    SdlWin *w = calloc(1, sizeof *w); w->p = p; w->owned = owned;
    JS_SetOpaque(o, w); return o;
}
static JSValue wrap_ren(JSContext *ctx, SDL_Renderer *p, bool owned) {
    if (!p) return JS_NULL;
    JSValue o = JS_NewObjectClass(ctx, CLS_SDL_REN);
    SdlRen *r = calloc(1, sizeof *r); r->p = p; r->owned = owned;
    JS_SetOpaque(o, r); return o;
}
static JSValue wrap_tex(JSContext *ctx, SDL_Texture *p) {
    if (!p) return JS_NULL;
    JSValue o = JS_NewObjectClass(ctx, CLS_SDL_TEX);
    SdlTex *t = calloc(1, sizeof *t); t->p = p;
    JS_SetOpaque(o, t); return o;
}
static JSValue wrap_surf(JSContext *ctx, SDL_Surface *p) {
    if (!p) return JS_NULL;
    JSValue o = JS_NewObjectClass(ctx, CLS_SDL_SURF);
    SdlSurf *s = calloc(1, sizeof *s); s->p = p;
    JS_SetOpaque(o, s); return o;
}
static JSValue wrap_cur(JSContext *ctx, SDL_Cursor *p) {
    if (!p) return JS_NULL;
    JSValue o = JS_NewObjectClass(ctx, CLS_SDL_CUR);
    SdlCur *c = calloc(1, sizeof *c); c->p = p;
    JS_SetOpaque(o, c); return o;
}
static JSValue wrap_gp(JSContext *ctx, SDL_Gamepad *p) {
    if (!p) return JS_NULL;
    JSValue o = JS_NewObjectClass(ctx, CLS_SDL_GP);
    SdlGp *g = calloc(1, sizeof *g); g->p = p;
    JS_SetOpaque(o, g); return o;
}
static JSValue wrap_astream(JSContext *ctx, SDL_AudioStream *p) {
    if (!p) return JS_NULL;
    JSValue o = JS_NewObjectClass(ctx, CLS_SDL_ASTREAM);
    SdlAStream *a = calloc(1, sizeof *a); a->p = p;
    JS_SetOpaque(o, a); return o;
}

static SDL_Window *get_win(JSValueConst v) { SdlWin *w = JS_GetOpaque(v, CLS_SDL_WIN); return w ? w->p : NULL; }
static SDL_Renderer *get_ren(JSValueConst v) { SdlRen *r = JS_GetOpaque(v, CLS_SDL_REN); return r ? r->p : NULL; }
static SDL_Texture *get_tex(JSValueConst v) { SdlTex *t = JS_GetOpaque(v, CLS_SDL_TEX); return t ? t->p : NULL; }
static SDL_Surface *get_surf(JSValueConst v) { SdlSurf *s = JS_GetOpaque(v, CLS_SDL_SURF); return s ? s->p : NULL; }
static SDL_Cursor *get_cur(JSValueConst v) { SdlCur *c = JS_GetOpaque(v, CLS_SDL_CUR); return c ? c->p : NULL; }
static SDL_Gamepad *get_gp(JSValueConst v) { SdlGp *g = JS_GetOpaque(v, CLS_SDL_GP); return g ? g->p : NULL; }
static SDL_AudioStream *get_astream(JSValueConst v) { SdlAStream *a = JS_GetOpaque(v, CLS_SDL_ASTREAM); return a ? a->p : NULL; }

static bool read_frect(JSContext *ctx, JSValueConst v, SDL_FRect *r) {
    if (!JS_IsObject(v)) return false;
    double x = 0, y = 0, w = 0, h = 0;
    JSValue jx = JS_GetPropertyStr(ctx, v, "x"), jy = JS_GetPropertyStr(ctx, v, "y"),
            jw = JS_GetPropertyStr(ctx, v, "w"), jh = JS_GetPropertyStr(ctx, v, "h");
    JS_ToFloat64(ctx, &x, jx); JS_ToFloat64(ctx, &y, jy);
    JS_ToFloat64(ctx, &w, jw); JS_ToFloat64(ctx, &h, jh);
    JS_FreeValue(ctx, jx); JS_FreeValue(ctx, jy); JS_FreeValue(ctx, jw); JS_FreeValue(ctx, jh);
    r->x = (float)x; r->y = (float)y; r->w = (float)w; r->h = (float)h;
    return true;
}

static bool read_rect(JSContext *ctx, JSValueConst v, SDL_Rect *r) {
    SDL_FRect fr;
    if (!read_frect(ctx, v, &fr)) return false;
    r->x = (int)fr.x; r->y = (int)fr.y; r->w = (int)fr.w; r->h = (int)fr.h;
    return true;
}

static const uint8_t *get_bytes(JSContext *ctx, JSValueConst v, size_t *len) {
    size_t off = 0, blen = 0;
    JSValue ab = JS_GetTypedArrayBuffer(ctx, v, &off, &blen, NULL);
    if (!JS_IsException(ab)) {
        size_t full = 0;
        uint8_t *p = JS_GetArrayBuffer(ctx, &full, ab);
        JS_FreeValue(ctx, ab);
        if (p) { *len = blen; return p + off; }
    } else {
        JS_FreeValue(ctx, JS_GetException(ctx));
    }
    return JS_GetArrayBuffer(ctx, len, v);
}

/* ------------------------------------------------------------------ */
/* Core / Init / Error / Hints / Time                                   */
/* ------------------------------------------------------------------ */

static JSValue s_init(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    uint32_t f = SDL_INIT_VIDEO | SDL_INIT_EVENTS;
    if (argc > 0) JS_ToUint32(ctx, &f, argv[0]);
    return JS_NewBool(ctx, SDL_Init(f));
}
static JSValue s_init_sub(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    uint32_t f = 0; JS_ToUint32(ctx, &f, argv[0]);
    return JS_NewBool(ctx, SDL_InitSubSystem(f));
}
static JSValue s_quit_sub(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    uint32_t f = 0; JS_ToUint32(ctx, &f, argv[0]);
    SDL_QuitSubSystem(f); return JS_UNDEFINED;
}
static JSValue s_was_init(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    uint32_t f = 0; if (argc > 0) JS_ToUint32(ctx, &f, argv[0]);
    return JS_NewUint32(ctx, SDL_WasInit(f));
}
static JSValue s_quit(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { SDL_Quit(); return JS_UNDEFINED; }
static JSValue s_get_error(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { return JS_NewString(ctx, SDL_GetError()); }
static JSValue s_clear_error(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { SDL_ClearError(); return JS_UNDEFINED; }
static JSValue s_get_version(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    int v = SDL_GetVersion();
    JSValue o = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, o, "major", JS_NewInt32(ctx, SDL_VERSIONNUM_MAJOR(v)));
    JS_SetPropertyStr(ctx, o, "minor", JS_NewInt32(ctx, SDL_VERSIONNUM_MINOR(v)));
    JS_SetPropertyStr(ctx, o, "micro", JS_NewInt32(ctx, SDL_VERSIONNUM_MICRO(v)));
    JS_SetPropertyStr(ctx, o, "raw", JS_NewInt32(ctx, v));
    return o;
}
static JSValue s_get_revision(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { return JS_NewString(ctx, SDL_GetRevision()); }
static JSValue s_get_platform(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { return JS_NewString(ctx, SDL_GetPlatform()); }
static JSValue s_set_hint(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    const char *n = JS_ToCString(ctx, argv[0]), *v = JS_ToCString(ctx, argv[1]);
    bool ok = n && v ? SDL_SetHint(n, v) : false;
    JS_FreeCString(ctx, n); JS_FreeCString(ctx, v);
    return JS_NewBool(ctx, ok);
}
static JSValue s_get_hint(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    const char *n = JS_ToCString(ctx, argv[0]);
    const char *v = n ? SDL_GetHint(n) : NULL;
    JS_FreeCString(ctx, n);
    return v ? JS_NewString(ctx, v) : JS_NULL;
}
static JSValue s_get_ticks(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { return JS_NewFloat64(ctx, (double)SDL_GetTicks()); }
static JSValue s_get_ticks_ns(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { return JS_NewFloat64(ctx, (double)SDL_GetTicksNS()); }
static JSValue s_get_perf_counter(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { return JS_NewFloat64(ctx, (double)SDL_GetPerformanceCounter()); }
static JSValue s_get_perf_freq(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { return JS_NewFloat64(ctx, (double)SDL_GetPerformanceFrequency()); }
static JSValue s_delay(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    uint32_t ms = 0; JS_ToUint32(ctx, &ms, argv[0]); SDL_Delay(ms); return JS_UNDEFINED;
}
static JSValue s_delay_ns(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    double ns = 0; JS_ToFloat64(ctx, &ns, argv[0]); if (ns > 0) SDL_DelayNS((Uint64)ns); return JS_UNDEFINED;
}

/* ------------------------------------------------------------------ */
/* Video / Displays / Windows                                           */
/* ------------------------------------------------------------------ */

static JSValue s_get_displays(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    int n = 0;
    SDL_DisplayID *ids = SDL_GetDisplays(&n);
    JSValue arr = JS_NewArray(ctx);
    for (int i = 0; i < n; i++) JS_SetPropertyUint32(ctx, arr, i, JS_NewUint32(ctx, ids[i]));
    SDL_free(ids);
    return arr;
}
static JSValue s_get_primary_display(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { return JS_NewUint32(ctx, SDL_GetPrimaryDisplay()); }
static JSValue s_get_display_bounds(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    uint32_t id = 0; JS_ToUint32(ctx, &id, argv[0]);
    SDL_Rect r;
    if (!SDL_GetDisplayBounds(id, &r)) return JS_NULL;
    JSValue o = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, o, "x", JS_NewInt32(ctx, r.x));
    JS_SetPropertyStr(ctx, o, "y", JS_NewInt32(ctx, r.y));
    JS_SetPropertyStr(ctx, o, "w", JS_NewInt32(ctx, r.w));
    JS_SetPropertyStr(ctx, o, "h", JS_NewInt32(ctx, r.h));
    return o;
}
static JSValue s_get_display_usable_bounds(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    uint32_t id = 0; JS_ToUint32(ctx, &id, argv[0]);
    SDL_Rect r;
    if (!SDL_GetDisplayUsableBounds(id, &r)) return JS_NULL;
    JSValue o = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, o, "x", JS_NewInt32(ctx, r.x));
    JS_SetPropertyStr(ctx, o, "y", JS_NewInt32(ctx, r.y));
    JS_SetPropertyStr(ctx, o, "w", JS_NewInt32(ctx, r.w));
    JS_SetPropertyStr(ctx, o, "h", JS_NewInt32(ctx, r.h));
    return o;
}
static JSValue s_get_display_mode(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    uint32_t id = 0; JS_ToUint32(ctx, &id, argv[0]);
    const SDL_DisplayMode *m = SDL_GetCurrentDisplayMode(id);
    if (!m) return JS_NULL;
    JSValue o = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, o, "w", JS_NewInt32(ctx, m->w));
    JS_SetPropertyStr(ctx, o, "h", JS_NewInt32(ctx, m->h));
    JS_SetPropertyStr(ctx, o, "pixelDensity", JS_NewFloat64(ctx, m->pixel_density));
    JS_SetPropertyStr(ctx, o, "refreshRate", JS_NewFloat64(ctx, m->refresh_rate));
    JS_SetPropertyStr(ctx, o, "format", JS_NewUint32(ctx, m->format));
    return o;
}
static JSValue s_get_display_scale(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    uint32_t id = 0; JS_ToUint32(ctx, &id, argv[0]);
    return JS_NewFloat64(ctx, SDL_GetDisplayContentScale(id));
}

static JSValue s_create_window(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    const char *title = argc > 0 ? JS_ToCString(ctx, argv[0]) : "SDL3";
    int32_t w = 800, h = 600; double flags = 0;
    if (argc > 1) JS_ToInt32(ctx, &w, argv[1]);
    if (argc > 2) JS_ToInt32(ctx, &h, argv[2]);
    if (argc > 3) JS_ToFloat64(ctx, &flags, argv[3]);
    SDL_Window *win = SDL_CreateWindow(title ? title : "SDL3", w, h, (SDL_WindowFlags)flags);
    if (argc > 0) JS_FreeCString(ctx, title);
    return wrap_win(ctx, win, true);
}
static JSValue s_create_win_ren(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    const char *title = argc > 0 ? JS_ToCString(ctx, argv[0]) : "SDL3";
    int32_t w = 800, h = 600; double flags = 0;
    if (argc > 1) JS_ToInt32(ctx, &w, argv[1]);
    if (argc > 2) JS_ToInt32(ctx, &h, argv[2]);
    if (argc > 3) JS_ToFloat64(ctx, &flags, argv[3]);
    SDL_Window *win = NULL; SDL_Renderer *ren = NULL;
    bool ok = SDL_CreateWindowAndRenderer(title ? title : "SDL3", w, h, (SDL_WindowFlags)flags, &win, &ren);
    if (argc > 0) JS_FreeCString(ctx, title);
    if (!ok) return JS_NULL;
    JSValue o = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, o, "window", wrap_win(ctx, win, true));
    JS_SetPropertyStr(ctx, o, "renderer", wrap_ren(ctx, ren, true));
    return o;
}
static JSValue s_destroy_win(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SdlWin *w = JS_GetOpaque(argv[0], CLS_SDL_WIN);
    if (w && w->p) { if (w->owned) SDL_DestroyWindow(w->p); w->p = NULL; }
    return JS_UNDEFINED;
}
static JSValue s_default_win(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    return wrap_win(ctx, (SDL_Window *)plat_get_sdl_window(), false);
}
static JSValue s_default_ren(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    return wrap_ren(ctx, (SDL_Renderer *)plat_get_sdl_renderer(), false);
}
static JSValue s_get_win_id(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Window *w = get_win(argv[0]); return JS_NewUint32(ctx, w ? SDL_GetWindowID(w) : 0);
}
static JSValue s_get_win_title(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Window *w = get_win(argv[0]); return JS_NewString(ctx, w ? SDL_GetWindowTitle(w) : "");
}
static JSValue s_set_win_title(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Window *w = get_win(argv[0]); const char *s = JS_ToCString(ctx, argv[1]);
    bool ok = w && s ? SDL_SetWindowTitle(w, s) : false;
    JS_FreeCString(ctx, s); return JS_NewBool(ctx, ok);
}
static JSValue s_get_win_size(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Window *w = get_win(argv[0]); int ww = 0, hh = 0;
    if (w) SDL_GetWindowSize(w, &ww, &hh);
    JSValue o = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, o, "w", JS_NewInt32(ctx, ww));
    JS_SetPropertyStr(ctx, o, "h", JS_NewInt32(ctx, hh));
    return o;
}
static JSValue s_set_win_size(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Window *w = get_win(argv[0]); int32_t ww = 0, hh = 0;
    JS_ToInt32(ctx, &ww, argv[1]); JS_ToInt32(ctx, &hh, argv[2]);
    return JS_NewBool(ctx, w ? SDL_SetWindowSize(w, ww, hh) : false);
}
static JSValue s_get_win_pixels(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Window *w = get_win(argv[0]); int ww = 0, hh = 0;
    if (w) SDL_GetWindowSizeInPixels(w, &ww, &hh);
    JSValue o = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, o, "w", JS_NewInt32(ctx, ww));
    JS_SetPropertyStr(ctx, o, "h", JS_NewInt32(ctx, hh));
    return o;
}
static JSValue s_get_win_pos(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Window *w = get_win(argv[0]); int x = 0, y = 0;
    if (w) SDL_GetWindowPosition(w, &x, &y);
    JSValue o = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, o, "x", JS_NewInt32(ctx, x));
    JS_SetPropertyStr(ctx, o, "y", JS_NewInt32(ctx, y));
    return o;
}
static JSValue s_set_win_pos(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Window *w = get_win(argv[0]); int32_t x = 0, y = 0;
    JS_ToInt32(ctx, &x, argv[1]); JS_ToInt32(ctx, &y, argv[2]);
    return JS_NewBool(ctx, w ? SDL_SetWindowPosition(w, x, y) : false);
}
static JSValue s_set_win_min(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Window *w = get_win(argv[0]); int32_t ww = 0, hh = 0;
    JS_ToInt32(ctx, &ww, argv[1]); JS_ToInt32(ctx, &hh, argv[2]);
    return JS_NewBool(ctx, w ? SDL_SetWindowMinimumSize(w, ww, hh) : false);
}
static JSValue s_set_win_max(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Window *w = get_win(argv[0]); int32_t ww = 0, hh = 0;
    JS_ToInt32(ctx, &ww, argv[1]); JS_ToInt32(ctx, &hh, argv[2]);
    return JS_NewBool(ctx, w ? SDL_SetWindowMaximumSize(w, ww, hh) : false);
}
static JSValue s_set_win_fs(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Window *w = get_win(argv[0]); return JS_NewBool(ctx, w ? SDL_SetWindowFullscreen(w, JS_ToBool(ctx, argv[1])) : false);
}
static JSValue s_set_win_resiz(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Window *w = get_win(argv[0]); return JS_NewBool(ctx, w ? SDL_SetWindowResizable(w, JS_ToBool(ctx, argv[1])) : false);
}
static JSValue s_set_win_bord(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Window *w = get_win(argv[0]); return JS_NewBool(ctx, w ? SDL_SetWindowBordered(w, JS_ToBool(ctx, argv[1])) : false);
}
static JSValue s_set_win_top(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Window *w = get_win(argv[0]); return JS_NewBool(ctx, w ? SDL_SetWindowAlwaysOnTop(w, JS_ToBool(ctx, argv[1])) : false);
}
static JSValue s_set_win_op(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Window *w = get_win(argv[0]); double op = 1; JS_ToFloat64(ctx, &op, argv[1]);
    return JS_NewBool(ctx, w ? SDL_SetWindowOpacity(w, (float)op) : false);
}
static JSValue s_get_win_op(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Window *w = get_win(argv[0]); return JS_NewFloat64(ctx, w ? SDL_GetWindowOpacity(w) : 1.0);
}
static JSValue s_get_win_flags(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Window *w = get_win(argv[0]); return JS_NewFloat64(ctx, w ? (double)SDL_GetWindowFlags(w) : 0);
}
static JSValue s_get_win_scale(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Window *w = get_win(argv[0]); return JS_NewFloat64(ctx, w ? SDL_GetWindowDisplayScale(w) : 1.0);
}
static JSValue s_min_win(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { SDL_Window *w = get_win(argv[0]); return JS_NewBool(ctx, w ? SDL_MinimizeWindow(w) : false); }
static JSValue s_max_win(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { SDL_Window *w = get_win(argv[0]); return JS_NewBool(ctx, w ? SDL_MaximizeWindow(w) : false); }
static JSValue s_rest_win(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { SDL_Window *w = get_win(argv[0]); return JS_NewBool(ctx, w ? SDL_RestoreWindow(w) : false); }
static JSValue s_show_win(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { SDL_Window *w = get_win(argv[0]); return JS_NewBool(ctx, w ? SDL_ShowWindow(w) : false); }
static JSValue s_hide_win(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { SDL_Window *w = get_win(argv[0]); return JS_NewBool(ctx, w ? SDL_HideWindow(w) : false); }
static JSValue s_raise_win(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { SDL_Window *w = get_win(argv[0]); return JS_NewBool(ctx, w ? SDL_RaiseWindow(w) : false); }
static JSValue s_set_win_icon(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Window *w = get_win(argv[0]); SDL_Surface *s = get_surf(argv[1]);
    return JS_NewBool(ctx, (w && s) ? SDL_SetWindowIcon(w, s) : false);
}

/* ------------------------------------------------------------------ */
/* 2D Renderer / Textures / Surfaces                                    */
/* ------------------------------------------------------------------ */

static JSValue s_create_ren(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Window *w = get_win(argv[0]);
    const char *name = (argc > 1 && !JS_IsNull(argv[1]) && !JS_IsUndefined(argv[1])) ? JS_ToCString(ctx, argv[1]) : NULL;
    SDL_Renderer *r = w ? SDL_CreateRenderer(w, name) : NULL;
    if (name) JS_FreeCString(ctx, name);
    return wrap_ren(ctx, r, true);
}
static JSValue s_destroy_ren(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SdlRen *r = JS_GetOpaque(argv[0], CLS_SDL_REN);
    if (r && r->p) { if (r->owned) SDL_DestroyRenderer(r->p); r->p = NULL; }
    return JS_UNDEFINED;
}
static JSValue s_get_ren_name(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Renderer *r = get_ren(argv[0]); const char *n = r ? SDL_GetRendererName(r) : NULL;
    return n ? JS_NewString(ctx, n) : JS_NULL;
}
static JSValue s_set_ren_color(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Renderer *r = get_ren(argv[0]);
    int32_t cr = 0, cg = 0, cb = 0, ca = 255;
    JS_ToInt32(ctx, &cr, argv[1]); JS_ToInt32(ctx, &cg, argv[2]); JS_ToInt32(ctx, &cb, argv[3]);
    if (argc > 4) JS_ToInt32(ctx, &ca, argv[4]);
    return JS_NewBool(ctx, r ? SDL_SetRenderDrawColor(r, (Uint8)cr, (Uint8)cg, (Uint8)cb, (Uint8)ca) : false);
}
static JSValue s_set_ren_color_f(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Renderer *r = get_ren(argv[0]);
    double cr = 0, cg = 0, cb = 0, ca = 1;
    JS_ToFloat64(ctx, &cr, argv[1]); JS_ToFloat64(ctx, &cg, argv[2]); JS_ToFloat64(ctx, &cb, argv[3]);
    if (argc > 4) JS_ToFloat64(ctx, &ca, argv[4]);
    return JS_NewBool(ctx, r ? SDL_SetRenderDrawColorFloat(r, (float)cr, (float)cg, (float)cb, (float)ca) : false);
}
static JSValue s_get_ren_color(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Renderer *r = get_ren(argv[0]); Uint8 cr = 0, cg = 0, cb = 0, ca = 0;
    if (r) SDL_GetRenderDrawColor(r, &cr, &cg, &cb, &ca);
    JSValue o = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, o, "r", JS_NewInt32(ctx, cr));
    JS_SetPropertyStr(ctx, o, "g", JS_NewInt32(ctx, cg));
    JS_SetPropertyStr(ctx, o, "b", JS_NewInt32(ctx, cb));
    JS_SetPropertyStr(ctx, o, "a", JS_NewInt32(ctx, ca));
    return o;
}
static JSValue s_set_ren_blend(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Renderer *r = get_ren(argv[0]); uint32_t m = 0; JS_ToUint32(ctx, &m, argv[1]);
    return JS_NewBool(ctx, r ? SDL_SetRenderDrawBlendMode(r, (SDL_BlendMode)m) : false);
}
static JSValue s_set_ren_vsync(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Renderer *r = get_ren(argv[0]); int32_t v = 1; JS_ToInt32(ctx, &v, argv[1]);
    return JS_NewBool(ctx, r ? SDL_SetRenderVSync(r, v) : false);
}
static JSValue s_set_ren_viewport(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Renderer *r = get_ren(argv[0]); SDL_Rect rc;
    bool has = argc > 1 && read_rect(ctx, argv[1], &rc);
    return JS_NewBool(ctx, r ? SDL_SetRenderViewport(r, has ? &rc : NULL) : false);
}
static JSValue s_set_ren_clip(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Renderer *r = get_ren(argv[0]); SDL_Rect rc;
    bool has = argc > 1 && read_rect(ctx, argv[1], &rc);
    return JS_NewBool(ctx, r ? SDL_SetRenderClipRect(r, has ? &rc : NULL) : false);
}
static JSValue s_set_ren_logical(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Renderer *r = get_ren(argv[0]); int32_t w = 0, h = 0, mode = 0;
    JS_ToInt32(ctx, &w, argv[1]); JS_ToInt32(ctx, &h, argv[2]);
    if (argc > 3) JS_ToInt32(ctx, &mode, argv[3]);
    return JS_NewBool(ctx, r ? SDL_SetRenderLogicalPresentation(r, w, h, (SDL_RendererLogicalPresentation)mode) : false);
}
static JSValue s_ren_clear(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Renderer *r = get_ren(argv[0]); return JS_NewBool(ctx, r ? SDL_RenderClear(r) : false);
}
static JSValue s_ren_present(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Renderer *r = get_ren(argv[0]); return JS_NewBool(ctx, r ? SDL_RenderPresent(r) : false);
}
static JSValue s_ren_point(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Renderer *r = get_ren(argv[0]); double x = 0, y = 0;
    JS_ToFloat64(ctx, &x, argv[1]); JS_ToFloat64(ctx, &y, argv[2]);
    return JS_NewBool(ctx, r ? SDL_RenderPoint(r, (float)x, (float)y) : false);
}
static JSValue s_ren_line(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Renderer *r = get_ren(argv[0]); double x1 = 0, y1 = 0, x2 = 0, y2 = 0;
    JS_ToFloat64(ctx, &x1, argv[1]); JS_ToFloat64(ctx, &y1, argv[2]);
    JS_ToFloat64(ctx, &x2, argv[3]); JS_ToFloat64(ctx, &y2, argv[4]);
    return JS_NewBool(ctx, r ? SDL_RenderLine(r, (float)x1, (float)y1, (float)x2, (float)y2) : false);
}
static JSValue s_ren_rect(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Renderer *r = get_ren(argv[0]); SDL_FRect rc;
    if (!r || !read_frect(ctx, argv[1], &rc)) return JS_FALSE;
    return JS_NewBool(ctx, SDL_RenderRect(r, &rc));
}
static JSValue s_ren_fill_rect(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Renderer *r = get_ren(argv[0]); SDL_FRect rc;
    if (!r || !read_frect(ctx, argv[1], &rc)) return JS_FALSE;
    return JS_NewBool(ctx, SDL_RenderFillRect(r, &rc));
}
static JSValue s_ren_debug_text(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Renderer *r = get_ren(argv[0]); double x = 0, y = 0;
    JS_ToFloat64(ctx, &x, argv[1]); JS_ToFloat64(ctx, &y, argv[2]);
    const char *s = JS_ToCString(ctx, argv[3]);
    bool ok = (r && s) ? SDL_RenderDebugText(r, (float)x, (float)y, s) : false;
    JS_FreeCString(ctx, s);
    return JS_NewBool(ctx, ok);
}
static JSValue s_create_tex(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Renderer *r = get_ren(argv[0]); uint32_t fmt = SDL_PIXELFORMAT_ABGR8888; int32_t acc = SDL_TEXTUREACCESS_STREAMING, w = 1, h = 1;
    JS_ToUint32(ctx, &fmt, argv[1]); JS_ToInt32(ctx, &acc, argv[2]);
    JS_ToInt32(ctx, &w, argv[3]); JS_ToInt32(ctx, &h, argv[4]);
    return wrap_tex(ctx, r ? SDL_CreateTexture(r, (SDL_PixelFormat)fmt, (SDL_TextureAccess)acc, w, h) : NULL);
}
static JSValue s_create_tex_surf(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Renderer *r = get_ren(argv[0]); SDL_Surface *s = get_surf(argv[1]);
    return wrap_tex(ctx, (r && s) ? SDL_CreateTextureFromSurface(r, s) : NULL);
}
static JSValue s_destroy_tex(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SdlTex *tx = JS_GetOpaque(argv[0], CLS_SDL_TEX);
    if (tx && tx->p) { SDL_DestroyTexture(tx->p); tx->p = NULL; }
    return JS_UNDEFINED;
}
static JSValue s_update_tex(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Texture *tx = get_tex(argv[0]); SDL_Rect rc;
    bool has_r = read_rect(ctx, argv[1], &rc);
    size_t len = 0; const uint8_t *px = get_bytes(ctx, argv[2], &len);
    int32_t pitch = 0; JS_ToInt32(ctx, &pitch, argv[3]);
    return JS_NewBool(ctx, (tx && px) ? SDL_UpdateTexture(tx, has_r ? &rc : NULL, px, pitch) : false);
}
static JSValue s_set_tex_col(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Texture *tx = get_tex(argv[0]); int32_t r = 255, g = 255, b = 255;
    JS_ToInt32(ctx, &r, argv[1]); JS_ToInt32(ctx, &g, argv[2]); JS_ToInt32(ctx, &b, argv[3]);
    return JS_NewBool(ctx, tx ? SDL_SetTextureColorMod(tx, (Uint8)r, (Uint8)g, (Uint8)b) : false);
}
static JSValue s_set_tex_alpha(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Texture *tx = get_tex(argv[0]); int32_t a = 255; JS_ToInt32(ctx, &a, argv[1]);
    return JS_NewBool(ctx, tx ? SDL_SetTextureAlphaMod(tx, (Uint8)a) : false);
}
static JSValue s_set_tex_blend(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Texture *tx = get_tex(argv[0]); uint32_t m = 0; JS_ToUint32(ctx, &m, argv[1]);
    return JS_NewBool(ctx, tx ? SDL_SetTextureBlendMode(tx, (SDL_BlendMode)m) : false);
}
static JSValue s_set_tex_scale(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Texture *tx = get_tex(argv[0]); int32_t m = 0; JS_ToInt32(ctx, &m, argv[1]);
    return JS_NewBool(ctx, tx ? SDL_SetTextureScaleMode(tx, (SDL_ScaleMode)m) : false);
}
static JSValue s_ren_tex(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Renderer *r = get_ren(argv[0]); SDL_Texture *tx = get_tex(argv[1]);
    SDL_FRect sr, dr;
    bool hs = argc > 2 && read_frect(ctx, argv[2], &sr);
    bool hd = argc > 3 && read_frect(ctx, argv[3], &dr);
    return JS_NewBool(ctx, (r && tx) ? SDL_RenderTexture(r, tx, hs ? &sr : NULL, hd ? &dr : NULL) : false);
}
static JSValue s_ren_tex_rot(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Renderer *r = get_ren(argv[0]); SDL_Texture *tx = get_tex(argv[1]);
    SDL_FRect sr, dr;
    bool hs = argc > 2 && read_frect(ctx, argv[2], &sr);
    bool hd = argc > 3 && read_frect(ctx, argv[3], &dr);
    double ang = 0; if (argc > 4) JS_ToFloat64(ctx, &ang, argv[4]);
    SDL_FPoint ctr; bool hc = false;
    if (argc > 5 && JS_IsObject(argv[5])) {
        double cx = 0, cy = 0;
        JSValue jx = JS_GetPropertyStr(ctx, argv[5], "x"), jy = JS_GetPropertyStr(ctx, argv[5], "y");
        JS_ToFloat64(ctx, &cx, jx); JS_ToFloat64(ctx, &cy, jy);
        JS_FreeValue(ctx, jx); JS_FreeValue(ctx, jy);
        ctr.x = (float)cx; ctr.y = (float)cy; hc = true;
    }
    int32_t flip = SDL_FLIP_NONE; if (argc > 6) JS_ToInt32(ctx, &flip, argv[6]);
    return JS_NewBool(ctx, (r && tx) ? SDL_RenderTextureRotated(r, tx, hs ? &sr : NULL, hd ? &dr : NULL, ang, hc ? &ctr : NULL, (SDL_FlipMode)flip) : false);
}
static JSValue s_create_surf(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    int32_t w = 1, h = 1; uint32_t fmt = SDL_PIXELFORMAT_ABGR8888;
    JS_ToInt32(ctx, &w, argv[0]); JS_ToInt32(ctx, &h, argv[1]);
    if (argc > 2) JS_ToUint32(ctx, &fmt, argv[2]);
    return wrap_surf(ctx, SDL_CreateSurface(w, h, (SDL_PixelFormat)fmt));
}
static JSValue s_destroy_surf(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SdlSurf *s = JS_GetOpaque(argv[0], CLS_SDL_SURF);
    if (s && s->p) { SDL_DestroySurface(s->p); s->p = NULL; }
    return JS_UNDEFINED;
}
static JSValue s_load_bmp(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    const char *p = JS_ToCString(ctx, argv[0]);
    SDL_Surface *s = p ? SDL_LoadBMP(p) : NULL;
    JS_FreeCString(ctx, p);
    return wrap_surf(ctx, s);
}
static JSValue s_save_bmp(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Surface *s = get_surf(argv[0]); const char *p = JS_ToCString(ctx, argv[1]);
    bool ok = (s && p) ? SDL_SaveBMP(s, p) : false;
    JS_FreeCString(ctx, p);
    return JS_NewBool(ctx, ok);
}
static JSValue s_blit_surf(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Surface *src = get_surf(argv[0]), *dst = get_surf(argv[2]);
    SDL_Rect sr, dr;
    bool hs = read_rect(ctx, argv[1], &sr), hd = argc > 3 && read_rect(ctx, argv[3], &dr);
    return JS_NewBool(ctx, (src && dst) ? SDL_BlitSurface(src, hs ? &sr : NULL, dst, hd ? &dr : NULL) : false);
}

/* ------------------------------------------------------------------ */
/* Events / Keyboard / Mouse / Cursor / Clipboard / Gamepad             */
/* ------------------------------------------------------------------ */

static JSValue event_to_js(JSContext *ctx, const SDL_Event *e) {
    JSValue o = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, o, "type", JS_NewUint32(ctx, e->type));
    JS_SetPropertyStr(ctx, o, "timestamp", JS_NewFloat64(ctx, (double)e->common.timestamp));
    switch (e->type) {
    case SDL_EVENT_KEY_DOWN: case SDL_EVENT_KEY_UP:
        JS_SetPropertyStr(ctx, o, "windowID", JS_NewUint32(ctx, e->key.windowID));
        JS_SetPropertyStr(ctx, o, "scancode", JS_NewInt32(ctx, e->key.scancode));
        JS_SetPropertyStr(ctx, o, "key", JS_NewUint32(ctx, e->key.key));
        JS_SetPropertyStr(ctx, o, "mod", JS_NewUint32(ctx, e->key.mod));
        JS_SetPropertyStr(ctx, o, "down", JS_NewBool(ctx, e->key.down));
        JS_SetPropertyStr(ctx, o, "repeat", JS_NewBool(ctx, e->key.repeat));
        break;
    case SDL_EVENT_TEXT_INPUT:
        JS_SetPropertyStr(ctx, o, "windowID", JS_NewUint32(ctx, e->text.windowID));
        JS_SetPropertyStr(ctx, o, "text", JS_NewString(ctx, e->text.text));
        break;
    case SDL_EVENT_MOUSE_MOTION:
        JS_SetPropertyStr(ctx, o, "windowID", JS_NewUint32(ctx, e->motion.windowID));
        JS_SetPropertyStr(ctx, o, "x", JS_NewFloat64(ctx, e->motion.x));
        JS_SetPropertyStr(ctx, o, "y", JS_NewFloat64(ctx, e->motion.y));
        JS_SetPropertyStr(ctx, o, "xrel", JS_NewFloat64(ctx, e->motion.xrel));
        JS_SetPropertyStr(ctx, o, "yrel", JS_NewFloat64(ctx, e->motion.yrel));
        JS_SetPropertyStr(ctx, o, "state", JS_NewUint32(ctx, e->motion.state));
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN: case SDL_EVENT_MOUSE_BUTTON_UP:
        JS_SetPropertyStr(ctx, o, "windowID", JS_NewUint32(ctx, e->button.windowID));
        JS_SetPropertyStr(ctx, o, "button", JS_NewInt32(ctx, e->button.button));
        JS_SetPropertyStr(ctx, o, "down", JS_NewBool(ctx, e->button.down));
        JS_SetPropertyStr(ctx, o, "clicks", JS_NewInt32(ctx, e->button.clicks));
        JS_SetPropertyStr(ctx, o, "x", JS_NewFloat64(ctx, e->button.x));
        JS_SetPropertyStr(ctx, o, "y", JS_NewFloat64(ctx, e->button.y));
        break;
    case SDL_EVENT_MOUSE_WHEEL:
        JS_SetPropertyStr(ctx, o, "windowID", JS_NewUint32(ctx, e->wheel.windowID));
        JS_SetPropertyStr(ctx, o, "x", JS_NewFloat64(ctx, e->wheel.x));
        JS_SetPropertyStr(ctx, o, "y", JS_NewFloat64(ctx, e->wheel.y));
        JS_SetPropertyStr(ctx, o, "mouseX", JS_NewFloat64(ctx, e->wheel.mouse_x));
        JS_SetPropertyStr(ctx, o, "mouseY", JS_NewFloat64(ctx, e->wheel.mouse_y));
        break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN: case SDL_EVENT_GAMEPAD_BUTTON_UP:
        JS_SetPropertyStr(ctx, o, "which", JS_NewUint32(ctx, e->gbutton.which));
        JS_SetPropertyStr(ctx, o, "button", JS_NewInt32(ctx, e->gbutton.button));
        JS_SetPropertyStr(ctx, o, "down", JS_NewBool(ctx, e->gbutton.down));
        break;
    case SDL_EVENT_GAMEPAD_AXIS_MOTION:
        JS_SetPropertyStr(ctx, o, "which", JS_NewUint32(ctx, e->gaxis.which));
        JS_SetPropertyStr(ctx, o, "axis", JS_NewInt32(ctx, e->gaxis.axis));
        JS_SetPropertyStr(ctx, o, "value", JS_NewInt32(ctx, e->gaxis.value));
        break;
    case SDL_EVENT_DROP_FILE: case SDL_EVENT_DROP_TEXT:
        JS_SetPropertyStr(ctx, o, "windowID", JS_NewUint32(ctx, e->drop.windowID));
        JS_SetPropertyStr(ctx, o, "x", JS_NewFloat64(ctx, e->drop.x));
        JS_SetPropertyStr(ctx, o, "y", JS_NewFloat64(ctx, e->drop.y));
        if (e->drop.data) JS_SetPropertyStr(ctx, o, "data", JS_NewString(ctx, e->drop.data));
        break;
    default:
        if (e->type >= SDL_EVENT_WINDOW_FIRST && e->type <= SDL_EVENT_WINDOW_LAST) {
            JS_SetPropertyStr(ctx, o, "windowID", JS_NewUint32(ctx, e->window.windowID));
            JS_SetPropertyStr(ctx, o, "data1", JS_NewInt32(ctx, e->window.data1));
            JS_SetPropertyStr(ctx, o, "data2", JS_NewInt32(ctx, e->window.data2));
        }
        break;
    }
    return o;
}

static JSValue s_poll_event(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Event e;
    if (!SDL_PollEvent(&e)) return JS_NULL;
    return event_to_js(ctx, &e);
}
static JSValue s_wait_event(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Event e;
    if (!SDL_WaitEvent(&e)) return JS_NULL;
    return event_to_js(ctx, &e);
}
static JSValue s_wait_event_to(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    int32_t ms = 0; JS_ToInt32(ctx, &ms, argv[0]);
    SDL_Event e;
    if (!SDL_WaitEventTimeout(&e, ms)) return JS_NULL;
    return event_to_js(ctx, &e);
}
static JSValue s_has_event(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    uint32_t tp = 0; JS_ToUint32(ctx, &tp, argv[0]); return JS_NewBool(ctx, SDL_HasEvent(tp));
}
static JSValue s_flush_events(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    uint32_t a = SDL_EVENT_FIRST, b = SDL_EVENT_LAST;
    if (argc > 0) JS_ToUint32(ctx, &a, argv[0]);
    if (argc > 1) JS_ToUint32(ctx, &b, argv[1]);
    SDL_FlushEvents(a, b); return JS_UNDEFINED;
}
static JSValue s_get_kb_state(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    int n = 0; const bool *st = SDL_GetKeyboardState(&n);
    JSValue arr = JS_NewArray(ctx);
    for (int i = 0; i < n; i++) JS_SetPropertyUint32(ctx, arr, i, JS_NewBool(ctx, st[i]));
    return arr;
}
static JSValue s_get_mod_state(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { return JS_NewUint32(ctx, SDL_GetModState()); }
static JSValue s_get_key_name(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    uint32_t k = 0; JS_ToUint32(ctx, &k, argv[0]); return JS_NewString(ctx, SDL_GetKeyName((SDL_Keycode)k));
}
static JSValue s_get_sc_name(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    int32_t sc = 0; JS_ToInt32(ctx, &sc, argv[0]); return JS_NewString(ctx, SDL_GetScancodeName((SDL_Scancode)sc));
}
static JSValue s_get_key_from_name(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    const char *s = JS_ToCString(ctx, argv[0]);
    SDL_Keycode k = s ? SDL_GetKeyFromName(s) : SDLK_UNKNOWN;
    JS_FreeCString(ctx, s); return JS_NewUint32(ctx, k);
}
static JSValue s_get_mouse_state(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    float x = 0, y = 0; SDL_MouseButtonFlags b = SDL_GetMouseState(&x, &y);
    JSValue o = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, o, "x", JS_NewFloat64(ctx, x));
    JS_SetPropertyStr(ctx, o, "y", JS_NewFloat64(ctx, y));
    JS_SetPropertyStr(ctx, o, "buttons", JS_NewUint32(ctx, b));
    return o;
}
static JSValue s_get_global_mouse(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    float x = 0, y = 0; SDL_MouseButtonFlags b = SDL_GetGlobalMouseState(&x, &y);
    JSValue o = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, o, "x", JS_NewFloat64(ctx, x));
    JS_SetPropertyStr(ctx, o, "y", JS_NewFloat64(ctx, y));
    JS_SetPropertyStr(ctx, o, "buttons", JS_NewUint32(ctx, b));
    return o;
}
static JSValue s_warp_mouse(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Window *w = get_win(argv[0]); double x = 0, y = 0;
    JS_ToFloat64(ctx, &x, argv[1]); JS_ToFloat64(ctx, &y, argv[2]);
    if (w) SDL_WarpMouseInWindow(w, (float)x, (float)y);
    return JS_UNDEFINED;
}
static JSValue s_set_rel_mouse(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Window *w = get_win(argv[0]); return JS_NewBool(ctx, w ? SDL_SetWindowRelativeMouseMode(w, JS_ToBool(ctx, argv[1])) : false);
}
static JSValue s_show_cursor(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { return JS_NewBool(ctx, SDL_ShowCursor()); }
static JSValue s_hide_cursor(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { return JS_NewBool(ctx, SDL_HideCursor()); }
static JSValue s_cursor_vis(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { return JS_NewBool(ctx, SDL_CursorVisible()); }
static JSValue s_create_sys_cur(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    int32_t id = 0; JS_ToInt32(ctx, &id, argv[0]);
    return wrap_cur(ctx, SDL_CreateSystemCursor((SDL_SystemCursor)id));
}
static JSValue s_set_cur(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Cursor *c = get_cur(argv[0]); return JS_NewBool(ctx, c ? SDL_SetCursor(c) : false);
}
static JSValue s_destroy_cur(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SdlCur *c = JS_GetOpaque(argv[0], CLS_SDL_CUR);
    if (c && c->p) { SDL_DestroyCursor(c->p); c->p = NULL; }
    return JS_UNDEFINED;
}
static JSValue s_start_text(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Window *w = get_win(argv[0]); return JS_NewBool(ctx, w ? SDL_StartTextInput(w) : false);
}
static JSValue s_stop_text(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Window *w = get_win(argv[0]); return JS_NewBool(ctx, w ? SDL_StopTextInput(w) : false);
}
static JSValue s_get_clip(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    char *s = SDL_GetClipboardText(); JSValue v = JS_NewString(ctx, s ? s : "");
    SDL_free(s); return v;
}
static JSValue s_set_clip(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    const char *s = JS_ToCString(ctx, argv[0]); bool ok = s ? SDL_SetClipboardText(s) : false;
    JS_FreeCString(ctx, s); return JS_NewBool(ctx, ok);
}
static JSValue s_has_clip(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { return JS_NewBool(ctx, SDL_HasClipboardText()); }

static JSValue s_get_gamepads(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    int n = 0; SDL_JoystickID *ids = SDL_GetGamepads(&n);
    JSValue arr = JS_NewArray(ctx);
    for (int i = 0; i < n; i++) JS_SetPropertyUint32(ctx, arr, i, JS_NewUint32(ctx, ids[i]));
    SDL_free(ids); return arr;
}
static JSValue s_open_gp(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    uint32_t id = 0; JS_ToUint32(ctx, &id, argv[0]);
    return wrap_gp(ctx, SDL_OpenGamepad((SDL_JoystickID)id));
}
static JSValue s_close_gp(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SdlGp *g = JS_GetOpaque(argv[0], CLS_SDL_GP);
    if (g && g->p) { SDL_CloseGamepad(g->p); g->p = NULL; }
    return JS_UNDEFINED;
}
static JSValue s_gp_name(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Gamepad *g = get_gp(argv[0]); const char *n = g ? SDL_GetGamepadName(g) : NULL;
    return n ? JS_NewString(ctx, n) : JS_NULL;
}
static JSValue s_gp_btn(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Gamepad *g = get_gp(argv[0]); int32_t b = 0; JS_ToInt32(ctx, &b, argv[1]);
    return JS_NewBool(ctx, g ? SDL_GetGamepadButton(g, (SDL_GamepadButton)b) : false);
}
static JSValue s_gp_axis(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Gamepad *g = get_gp(argv[0]); int32_t a = 0; JS_ToInt32(ctx, &a, argv[1]);
    return JS_NewInt32(ctx, g ? SDL_GetGamepadAxis(g, (SDL_GamepadAxis)a) : 0);
}
static JSValue s_gp_rumble(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_Gamepad *g = get_gp(argv[0]); uint32_t lo = 0, hi = 0, ms = 0;
    JS_ToUint32(ctx, &lo, argv[1]); JS_ToUint32(ctx, &hi, argv[2]); JS_ToUint32(ctx, &ms, argv[3]);
    return JS_NewBool(ctx, g ? SDL_RumbleGamepad(g, (Uint16)lo, (Uint16)hi, ms) : false);
}

/* ------------------------------------------------------------------ */
/* Audio / MessageBox / Filesystem / Power                              */
/* ------------------------------------------------------------------ */

static JSValue s_open_audio_stream(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    uint32_t dev = SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK;
    if (argc > 0 && !JS_IsNull(argv[0]) && !JS_IsUndefined(argv[0])) JS_ToUint32(ctx, &dev, argv[0]);
    SDL_AudioSpec spec = { SDL_AUDIO_F32, 2, 48000 };
    if (argc > 1 && JS_IsObject(argv[1])) {
        int32_t freq = 48000, ch = 2; uint32_t fmt = SDL_AUDIO_F32;
        JSValue jf = JS_GetPropertyStr(ctx, argv[1], "freq"), jc = JS_GetPropertyStr(ctx, argv[1], "channels"), jfmt = JS_GetPropertyStr(ctx, argv[1], "format");
        if (!JS_IsUndefined(jf)) JS_ToInt32(ctx, &freq, jf);
        if (!JS_IsUndefined(jc)) JS_ToInt32(ctx, &ch, jc);
        if (!JS_IsUndefined(jfmt)) JS_ToUint32(ctx, &fmt, jfmt);
        JS_FreeValue(ctx, jf); JS_FreeValue(ctx, jc); JS_FreeValue(ctx, jfmt);
        spec.freq = freq; spec.channels = ch; spec.format = (SDL_AudioFormat)fmt;
    }
    return wrap_astream(ctx, SDL_OpenAudioDeviceStream((SDL_AudioDeviceID)dev, &spec, NULL, NULL));
}
static JSValue s_put_audio_data(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_AudioStream *a = get_astream(argv[0]);
    size_t len = 0; const uint8_t *d = get_bytes(ctx, argv[1], &len);
    return JS_NewBool(ctx, (a && d) ? SDL_PutAudioStreamData(a, d, (int)len) : false);
}
static JSValue s_get_audio_queued(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_AudioStream *a = get_astream(argv[0]); return JS_NewInt32(ctx, a ? SDL_GetAudioStreamQueued(a) : 0);
}
static JSValue s_clear_audio(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_AudioStream *a = get_astream(argv[0]); return JS_NewBool(ctx, a ? SDL_ClearAudioStream(a) : false);
}
static JSValue s_pause_audio(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_AudioStream *a = get_astream(argv[0]); return JS_NewBool(ctx, a ? SDL_PauseAudioStreamDevice(a) : false);
}
static JSValue s_resume_audio(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SDL_AudioStream *a = get_astream(argv[0]); return JS_NewBool(ctx, a ? SDL_ResumeAudioStreamDevice(a) : false);
}
static JSValue s_destroy_audio(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    SdlAStream *a = JS_GetOpaque(argv[0], CLS_SDL_ASTREAM);
    if (a && a->p) { SDL_DestroyAudioStream(a->p); a->p = NULL; }
    return JS_UNDEFINED;
}
static JSValue s_msgbox(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    uint32_t fl = SDL_MESSAGEBOX_INFORMATION; JS_ToUint32(ctx, &fl, argv[0]);
    const char *title = JS_ToCString(ctx, argv[1]), *msg = JS_ToCString(ctx, argv[2]);
    SDL_Window *w = argc > 3 ? get_win(argv[3]) : NULL;
    bool ok = (title && msg) ? SDL_ShowSimpleMessageBox(fl, title, msg, w) : false;
    JS_FreeCString(ctx, title); JS_FreeCString(ctx, msg);
    return JS_NewBool(ctx, ok);
}
static JSValue s_base_path(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    const char *p = SDL_GetBasePath(); return p ? JS_NewString(ctx, p) : JS_NULL;
}
static JSValue s_pref_path(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    const char *org = JS_ToCString(ctx, argv[0]), *app = JS_ToCString(ctx, argv[1]);
    char *p = (org && app) ? SDL_GetPrefPath(org, app) : NULL;
    JS_FreeCString(ctx, org); JS_FreeCString(ctx, app);
    JSValue v = p ? JS_NewString(ctx, p) : JS_NULL;
    SDL_free(p); return v;
}
static JSValue s_power_info(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    int sec = 0, pct = 0; SDL_PowerState st = SDL_GetPowerInfo(&sec, &pct);
    JSValue o = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, o, "state", JS_NewInt32(ctx, st));
    JS_SetPropertyStr(ctx, o, "seconds", JS_NewInt32(ctx, sec));
    JS_SetPropertyStr(ctx, o, "percent", JS_NewInt32(ctx, pct));
    return o;
}

static const JSCFunctionListEntry sdl_funcs[] = {
    JS_CFUNC_DEF("init", 1, s_init),
    JS_CFUNC_DEF("initSubSystem", 1, s_init_sub),
    JS_CFUNC_DEF("quitSubSystem", 1, s_quit_sub),
    JS_CFUNC_DEF("wasInit", 1, s_was_init),
    JS_CFUNC_DEF("quit", 0, s_quit),
    JS_CFUNC_DEF("getError", 0, s_get_error),
    JS_CFUNC_DEF("clearError", 0, s_clear_error),
    JS_CFUNC_DEF("getVersion", 0, s_get_version),
    JS_CFUNC_DEF("getRevision", 0, s_get_revision),
    JS_CFUNC_DEF("getPlatform", 0, s_get_platform),
    JS_CFUNC_DEF("setHint", 2, s_set_hint),
    JS_CFUNC_DEF("getHint", 1, s_get_hint),
    JS_CFUNC_DEF("getTicks", 0, s_get_ticks),
    JS_CFUNC_DEF("getTicksNS", 0, s_get_ticks_ns),
    JS_CFUNC_DEF("getPerformanceCounter", 0, s_get_perf_counter),
    JS_CFUNC_DEF("getPerformanceFrequency", 0, s_get_perf_freq),
    JS_CFUNC_DEF("delay", 1, s_delay),
    JS_CFUNC_DEF("delayNS", 1, s_delay_ns),
    JS_CFUNC_DEF("getDisplays", 0, s_get_displays),
    JS_CFUNC_DEF("getPrimaryDisplay", 0, s_get_primary_display),
    JS_CFUNC_DEF("getDisplayBounds", 1, s_get_display_bounds),
    JS_CFUNC_DEF("getDisplayUsableBounds", 1, s_get_display_usable_bounds),
    JS_CFUNC_DEF("getCurrentDisplayMode", 1, s_get_display_mode),
    JS_CFUNC_DEF("getDisplayContentScale", 1, s_get_display_scale),
    JS_CFUNC_DEF("createWindow", 4, s_create_window),
    JS_CFUNC_DEF("createWindowAndRenderer", 4, s_create_win_ren),
    JS_CFUNC_DEF("destroyWindow", 1, s_destroy_win),
    JS_CFUNC_DEF("getDefaultWindow", 0, s_default_win),
    JS_CFUNC_DEF("getDefaultRenderer", 0, s_default_ren),
    JS_CFUNC_DEF("getWindowID", 1, s_get_win_id),
    JS_CFUNC_DEF("getWindowTitle", 1, s_get_win_title),
    JS_CFUNC_DEF("setWindowTitle", 2, s_set_win_title),
    JS_CFUNC_DEF("getWindowSize", 1, s_get_win_size),
    JS_CFUNC_DEF("setWindowSize", 3, s_set_win_size),
    JS_CFUNC_DEF("getWindowSizeInPixels", 1, s_get_win_pixels),
    JS_CFUNC_DEF("getWindowPosition", 1, s_get_win_pos),
    JS_CFUNC_DEF("setWindowPosition", 3, s_set_win_pos),
    JS_CFUNC_DEF("setWindowMinimumSize", 3, s_set_win_min),
    JS_CFUNC_DEF("setWindowMaximumSize", 3, s_set_win_max),
    JS_CFUNC_DEF("setWindowFullscreen", 2, s_set_win_fs),
    JS_CFUNC_DEF("setWindowResizable", 2, s_set_win_resiz),
    JS_CFUNC_DEF("setWindowBordered", 2, s_set_win_bord),
    JS_CFUNC_DEF("setWindowAlwaysOnTop", 2, s_set_win_top),
    JS_CFUNC_DEF("setWindowOpacity", 2, s_set_win_op),
    JS_CFUNC_DEF("getWindowOpacity", 1, s_get_win_op),
    JS_CFUNC_DEF("getWindowFlags", 1, s_get_win_flags),
    JS_CFUNC_DEF("getWindowDisplayScale", 1, s_get_win_scale),
    JS_CFUNC_DEF("minimizeWindow", 1, s_min_win),
    JS_CFUNC_DEF("maximizeWindow", 1, s_max_win),
    JS_CFUNC_DEF("restoreWindow", 1, s_rest_win),
    JS_CFUNC_DEF("showWindow", 1, s_show_win),
    JS_CFUNC_DEF("hideWindow", 1, s_hide_win),
    JS_CFUNC_DEF("raiseWindow", 1, s_raise_win),
    JS_CFUNC_DEF("setWindowIcon", 2, s_set_win_icon),
    JS_CFUNC_DEF("createRenderer", 2, s_create_ren),
    JS_CFUNC_DEF("destroyRenderer", 1, s_destroy_ren),
    JS_CFUNC_DEF("getRendererName", 1, s_get_ren_name),
    JS_CFUNC_DEF("setRenderDrawColor", 5, s_set_ren_color),
    JS_CFUNC_DEF("setRenderDrawColorFloat", 5, s_set_ren_color_f),
    JS_CFUNC_DEF("getRenderDrawColor", 1, s_get_ren_color),
    JS_CFUNC_DEF("setRenderDrawBlendMode", 2, s_set_ren_blend),
    JS_CFUNC_DEF("setRenderVSync", 2, s_set_ren_vsync),
    JS_CFUNC_DEF("setRenderViewport", 2, s_set_ren_viewport),
    JS_CFUNC_DEF("setRenderClipRect", 2, s_set_ren_clip),
    JS_CFUNC_DEF("setRenderLogicalPresentation", 4, s_set_ren_logical),
    JS_CFUNC_DEF("renderClear", 1, s_ren_clear),
    JS_CFUNC_DEF("renderPresent", 1, s_ren_present),
    JS_CFUNC_DEF("renderPoint", 3, s_ren_point),
    JS_CFUNC_DEF("renderLine", 5, s_ren_line),
    JS_CFUNC_DEF("renderRect", 2, s_ren_rect),
    JS_CFUNC_DEF("renderFillRect", 2, s_ren_fill_rect),
    JS_CFUNC_DEF("renderDebugText", 4, s_ren_debug_text),
    JS_CFUNC_DEF("createTexture", 5, s_create_tex),
    JS_CFUNC_DEF("createTextureFromSurface", 2, s_create_tex_surf),
    JS_CFUNC_DEF("destroyTexture", 1, s_destroy_tex),
    JS_CFUNC_DEF("updateTexture", 4, s_update_tex),
    JS_CFUNC_DEF("setTextureColorMod", 4, s_set_tex_col),
    JS_CFUNC_DEF("setTextureAlphaMod", 2, s_set_tex_alpha),
    JS_CFUNC_DEF("setTextureBlendMode", 2, s_set_tex_blend),
    JS_CFUNC_DEF("setTextureScaleMode", 2, s_set_tex_scale),
    JS_CFUNC_DEF("renderTexture", 4, s_ren_tex),
    JS_CFUNC_DEF("renderTextureRotated", 7, s_ren_tex_rot),
    JS_CFUNC_DEF("createSurface", 3, s_create_surf),
    JS_CFUNC_DEF("destroySurface", 1, s_destroy_surf),
    JS_CFUNC_DEF("loadBMP", 1, s_load_bmp),
    JS_CFUNC_DEF("saveBMP", 2, s_save_bmp),
    JS_CFUNC_DEF("blitSurface", 4, s_blit_surf),
    JS_CFUNC_DEF("pollEvent", 0, s_poll_event),
    JS_CFUNC_DEF("waitEvent", 0, s_wait_event),
    JS_CFUNC_DEF("waitEventTimeout", 1, s_wait_event_to),
    JS_CFUNC_DEF("hasEvent", 1, s_has_event),
    JS_CFUNC_DEF("flushEvents", 2, s_flush_events),
    JS_CFUNC_DEF("getKeyboardState", 0, s_get_kb_state),
    JS_CFUNC_DEF("getModState", 0, s_get_mod_state),
    JS_CFUNC_DEF("getKeyName", 1, s_get_key_name),
    JS_CFUNC_DEF("getScancodeName", 1, s_get_sc_name),
    JS_CFUNC_DEF("getKeyFromName", 1, s_get_key_from_name),
    JS_CFUNC_DEF("getMouseState", 0, s_get_mouse_state),
    JS_CFUNC_DEF("getGlobalMouseState", 0, s_get_global_mouse),
    JS_CFUNC_DEF("warpMouseInWindow", 3, s_warp_mouse),
    JS_CFUNC_DEF("setWindowRelativeMouseMode", 2, s_set_rel_mouse),
    JS_CFUNC_DEF("showCursor", 0, s_show_cursor),
    JS_CFUNC_DEF("hideCursor", 0, s_hide_cursor),
    JS_CFUNC_DEF("cursorVisible", 0, s_cursor_vis),
    JS_CFUNC_DEF("createSystemCursor", 1, s_create_sys_cur),
    JS_CFUNC_DEF("setCursor", 1, s_set_cur),
    JS_CFUNC_DEF("destroyCursor", 1, s_destroy_cur),
    JS_CFUNC_DEF("startTextInput", 1, s_start_text),
    JS_CFUNC_DEF("stopTextInput", 1, s_stop_text),
    JS_CFUNC_DEF("getClipboardText", 0, s_get_clip),
    JS_CFUNC_DEF("setClipboardText", 1, s_set_clip),
    JS_CFUNC_DEF("hasClipboardText", 0, s_has_clip),
    JS_CFUNC_DEF("getGamepads", 0, s_get_gamepads),
    JS_CFUNC_DEF("openGamepad", 1, s_open_gp),
    JS_CFUNC_DEF("closeGamepad", 1, s_close_gp),
    JS_CFUNC_DEF("getGamepadName", 1, s_gp_name),
    JS_CFUNC_DEF("getGamepadButton", 2, s_gp_btn),
    JS_CFUNC_DEF("getGamepadAxis", 2, s_gp_axis),
    JS_CFUNC_DEF("rumbleGamepad", 4, s_gp_rumble),
    JS_CFUNC_DEF("openAudioDeviceStream", 2, s_open_audio_stream),
    JS_CFUNC_DEF("putAudioStreamData", 2, s_put_audio_data),
    JS_CFUNC_DEF("getAudioStreamQueued", 1, s_get_audio_queued),
    JS_CFUNC_DEF("clearAudioStream", 1, s_clear_audio),
    JS_CFUNC_DEF("pauseAudioStreamDevice", 1, s_pause_audio),
    JS_CFUNC_DEF("resumeAudioStreamDevice", 1, s_resume_audio),
    JS_CFUNC_DEF("destroyAudioStream", 1, s_destroy_audio),
    JS_CFUNC_DEF("showSimpleMessageBox", 4, s_msgbox),
    JS_CFUNC_DEF("getBasePath", 0, s_base_path),
    JS_CFUNC_DEF("getPrefPath", 2, s_pref_path),
    JS_CFUNC_DEF("getPowerInfo", 0, s_power_info),
    /* Constants */
    JS_PROP_INT64_DEF("INIT_AUDIO", SDL_INIT_AUDIO, JS_PROP_C_W_E),
    JS_PROP_INT64_DEF("INIT_VIDEO", SDL_INIT_VIDEO, JS_PROP_C_W_E),
    JS_PROP_INT64_DEF("INIT_JOYSTICK", SDL_INIT_JOYSTICK, JS_PROP_C_W_E),
    JS_PROP_INT64_DEF("INIT_HAPTIC", SDL_INIT_HAPTIC, JS_PROP_C_W_E),
    JS_PROP_INT64_DEF("INIT_GAMEPAD", SDL_INIT_GAMEPAD, JS_PROP_C_W_E),
    JS_PROP_INT64_DEF("INIT_EVENTS", SDL_INIT_EVENTS, JS_PROP_C_W_E),
    JS_PROP_INT64_DEF("WINDOW_FULLSCREEN", SDL_WINDOW_FULLSCREEN, JS_PROP_C_W_E),
    JS_PROP_INT64_DEF("WINDOW_HIDDEN", SDL_WINDOW_HIDDEN, JS_PROP_C_W_E),
    JS_PROP_INT64_DEF("WINDOW_BORDERLESS", SDL_WINDOW_BORDERLESS, JS_PROP_C_W_E),
    JS_PROP_INT64_DEF("WINDOW_RESIZABLE", SDL_WINDOW_RESIZABLE, JS_PROP_C_W_E),
    JS_PROP_INT64_DEF("WINDOW_MINIMIZED", SDL_WINDOW_MINIMIZED, JS_PROP_C_W_E),
    JS_PROP_INT64_DEF("WINDOW_MAXIMIZED", SDL_WINDOW_MAXIMIZED, JS_PROP_C_W_E),
    JS_PROP_INT64_DEF("WINDOW_HIGH_PIXEL_DENSITY", SDL_WINDOW_HIGH_PIXEL_DENSITY, JS_PROP_C_W_E),
    JS_PROP_INT64_DEF("WINDOW_ALWAYS_ON_TOP", SDL_WINDOW_ALWAYS_ON_TOP, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("EVENT_QUIT", SDL_EVENT_QUIT, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("EVENT_WINDOW_CLOSE_REQUESTED", SDL_EVENT_WINDOW_CLOSE_REQUESTED, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("EVENT_WINDOW_RESIZED", SDL_EVENT_WINDOW_RESIZED, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("EVENT_WINDOW_MOVED", SDL_EVENT_WINDOW_MOVED, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("EVENT_KEY_DOWN", SDL_EVENT_KEY_DOWN, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("EVENT_KEY_UP", SDL_EVENT_KEY_UP, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("EVENT_TEXT_INPUT", SDL_EVENT_TEXT_INPUT, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("EVENT_MOUSE_MOTION", SDL_EVENT_MOUSE_MOTION, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("EVENT_MOUSE_BUTTON_DOWN", SDL_EVENT_MOUSE_BUTTON_DOWN, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("EVENT_MOUSE_BUTTON_UP", SDL_EVENT_MOUSE_BUTTON_UP, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("EVENT_MOUSE_WHEEL", SDL_EVENT_MOUSE_WHEEL, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("EVENT_GAMEPAD_BUTTON_DOWN", SDL_EVENT_GAMEPAD_BUTTON_DOWN, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("EVENT_GAMEPAD_BUTTON_UP", SDL_EVENT_GAMEPAD_BUTTON_UP, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("EVENT_GAMEPAD_AXIS_MOTION", SDL_EVENT_GAMEPAD_AXIS_MOTION, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("EVENT_DROP_FILE", SDL_EVENT_DROP_FILE, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("EVENT_DROP_TEXT", SDL_EVENT_DROP_TEXT, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("BUTTON_LEFT", SDL_BUTTON_LEFT, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("BUTTON_MIDDLE", SDL_BUTTON_MIDDLE, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("BUTTON_RIGHT", SDL_BUTTON_RIGHT, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("PIXELFORMAT_RGBA8888", SDL_PIXELFORMAT_RGBA8888, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("PIXELFORMAT_ABGR8888", SDL_PIXELFORMAT_ABGR8888, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("PIXELFORMAT_ARGB8888", SDL_PIXELFORMAT_ARGB8888, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("PIXELFORMAT_RGB24", SDL_PIXELFORMAT_RGB24, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("TEXTUREACCESS_STATIC", SDL_TEXTUREACCESS_STATIC, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("TEXTUREACCESS_STREAMING", SDL_TEXTUREACCESS_STREAMING, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("TEXTUREACCESS_TARGET", SDL_TEXTUREACCESS_TARGET, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("BLENDMODE_NONE", SDL_BLENDMODE_NONE, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("BLENDMODE_BLEND", SDL_BLENDMODE_BLEND, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("BLENDMODE_ADD", SDL_BLENDMODE_ADD, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("BLENDMODE_MOD", SDL_BLENDMODE_MOD, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("BLENDMODE_MUL", SDL_BLENDMODE_MUL, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("SCALEMODE_NEAREST", SDL_SCALEMODE_NEAREST, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("SCALEMODE_LINEAR", SDL_SCALEMODE_LINEAR, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("FLIP_NONE", SDL_FLIP_NONE, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("FLIP_HORIZONTAL", SDL_FLIP_HORIZONTAL, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("FLIP_VERTICAL", SDL_FLIP_VERTICAL, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("LOGICAL_PRESENTATION_DISABLED", SDL_LOGICAL_PRESENTATION_DISABLED, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("LOGICAL_PRESENTATION_STRETCH", SDL_LOGICAL_PRESENTATION_STRETCH, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("LOGICAL_PRESENTATION_LETTERBOX", SDL_LOGICAL_PRESENTATION_LETTERBOX, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("LOGICAL_PRESENTATION_OVERSCAN", SDL_LOGICAL_PRESENTATION_OVERSCAN, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("LOGICAL_PRESENTATION_INTEGER_SCALE", SDL_LOGICAL_PRESENTATION_INTEGER_SCALE, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("SYSTEM_CURSOR_DEFAULT", SDL_SYSTEM_CURSOR_DEFAULT, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("SYSTEM_CURSOR_TEXT", SDL_SYSTEM_CURSOR_TEXT, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("SYSTEM_CURSOR_WAIT", SDL_SYSTEM_CURSOR_WAIT, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("SYSTEM_CURSOR_CROSSHAIR", SDL_SYSTEM_CURSOR_CROSSHAIR, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("SYSTEM_CURSOR_POINTER", SDL_SYSTEM_CURSOR_POINTER, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("AUDIO_U8", SDL_AUDIO_U8, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("AUDIO_S16", SDL_AUDIO_S16, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("AUDIO_S32", SDL_AUDIO_S32, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("AUDIO_F32", SDL_AUDIO_F32, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("AUDIO_DEVICE_DEFAULT_PLAYBACK", SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("MESSAGEBOX_ERROR", SDL_MESSAGEBOX_ERROR, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("MESSAGEBOX_WARNING", SDL_MESSAGEBOX_WARNING, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("MESSAGEBOX_INFORMATION", SDL_MESSAGEBOX_INFORMATION, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("SCANCODE_ESCAPE", SDL_SCANCODE_ESCAPE, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("SCANCODE_SPACE", SDL_SCANCODE_SPACE, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("SCANCODE_RETURN", SDL_SCANCODE_RETURN, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("SCANCODE_LEFT", SDL_SCANCODE_LEFT, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("SCANCODE_RIGHT", SDL_SCANCODE_RIGHT, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("SCANCODE_UP", SDL_SCANCODE_UP, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("SCANCODE_DOWN", SDL_SCANCODE_DOWN, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("SCANCODE_W", SDL_SCANCODE_W, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("SCANCODE_A", SDL_SCANCODE_A, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("SCANCODE_S", SDL_SCANCODE_S, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("SCANCODE_D", SDL_SCANCODE_D, JS_PROP_C_W_E),
};

void js_sdl_init(JSContext *ctx, JSValue global) {
    JSRuntime *rt = JS_GetRuntime(ctx);
    JS_NewClassID(rt, &CLS_SDL_WIN); JS_NewClass(rt, CLS_SDL_WIN, &def_win);
    JS_NewClassID(rt, &CLS_SDL_REN); JS_NewClass(rt, CLS_SDL_REN, &def_ren);
    JS_NewClassID(rt, &CLS_SDL_TEX); JS_NewClass(rt, CLS_SDL_TEX, &def_tex);
    JS_NewClassID(rt, &CLS_SDL_SURF); JS_NewClass(rt, CLS_SDL_SURF, &def_surf);
    JS_NewClassID(rt, &CLS_SDL_CUR); JS_NewClass(rt, CLS_SDL_CUR, &def_cur);
    JS_NewClassID(rt, &CLS_SDL_GP); JS_NewClass(rt, CLS_SDL_GP, &def_gp);
    JS_NewClassID(rt, &CLS_SDL_ASTREAM); JS_NewClass(rt, CLS_SDL_ASTREAM, &def_astream);

    JSValue sdl = JS_NewObject(ctx);
    JS_SetPropertyFunctionList(ctx, sdl, sdl_funcs, sizeof sdl_funcs / sizeof sdl_funcs[0]);
    JS_SetPropertyStr(ctx, global, "sdl", sdl);
}
void js_sdl_shutdown(JSContext *ctx) { (void)ctx; }
#else
void js_sdl_init(JSContext *ctx, JSValue global) {
    JS_SetPropertyStr(ctx, global, "sdl", JS_UNDEFINED);
}
void js_sdl_shutdown(JSContext *ctx) { (void)ctx; }
#endif
