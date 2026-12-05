/*
 * Canvas 2D bindings: HTMLCanvasElement, CanvasRenderingContext2D, Path2D,
 * CanvasGradient, CanvasPattern, ImageBitmap.
 */
#include "oni.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

static JSClassID CLS_CANVAS, CLS_CTX, CLS_PATH2D, CLS_GRADIENT, CLS_PATTERN, CLS_BITMAP;
static JSValue g_proto_ctx, g_proto_gradient, g_proto_pattern, g_proto_bitmap, g_proto_path2d, g_proto_canvas;

typedef struct CtxData {
    Canvas2D c2d;
    JSValue canvas;       /* owning canvas object */
} CtxData;
typedef struct { Path p; } PathData;
typedef struct { Gradient *g; } GradData;
typedef struct { PatternData *p; } PatData;
typedef struct { Pixmap *pm; } BitmapData;

/* ------------------------------------------------------------------ */
/* helpers                                                              */
/* ------------------------------------------------------------------ */

static JSValue throw_dom(JSContext *ctx, const char *name, const char *msg) {
    JSValue g = JS_GetGlobalObject(ctx);
    JSValue C = JS_GetPropertyStr(ctx, g, "DOMException");
    JS_FreeValue(ctx, g);
    if (JS_IsFunction(ctx, C)) {
        JSValue a[2] = { JS_NewString(ctx, msg), JS_NewString(ctx, name) };
        JSValue e = JS_CallConstructor(ctx, C, 2, a);
        JS_FreeValue(ctx, a[0]); JS_FreeValue(ctx, a[1]); JS_FreeValue(ctx, C);
        return JS_Throw(ctx, e);
    }
    JS_FreeValue(ctx, C);
    return JS_ThrowTypeError(ctx, "%s: %s", name, msg);
}

/* returns 1 ok, 0 non-finite (ignore call), -1 exception */
static int get_nums(JSContext *ctx, int argc, JSValueConst *argv, int n, double *out) {
    if (argc < n) { JS_ThrowTypeError(ctx, "%d argument%s required, but only %d present", n, n == 1 ? "" : "s", argc); return -1; }
    int ok = 1;
    for (int i = 0; i < n; i++) {
        if (JS_ToFloat64(ctx, &out[i], argv[i])) return -1;
        if (!isfinite(out[i])) ok = 0;
    }
    return ok;
}
#define NUMS(n) double a[n]; { int _r = get_nums(ctx, argc, argv, n, a); if (_r < 0) return JS_EXCEPTION; if (_r == 0) return JS_UNDEFINED; }

static bool read_matrix(JSContext *ctx, JSValueConst v, Mat *m) {
    if (!JS_IsObject(v)) return false;
    static const char *k[6] = { "a", "b", "c", "d", "e", "f" };
    double d[6];
    for (int i = 0; i < 6; i++) {
        JSValue p = JS_GetPropertyStr(ctx, v, k[i]);
        int r = JS_ToFloat64(ctx, &d[i], p);
        JS_FreeValue(ctx, p);
        if (r) { JS_FreeValue(ctx, JS_GetException(ctx)); return false; }
    }
    m->a = d[0]; m->b = d[1]; m->c = d[2]; m->d = d[3]; m->e = d[4]; m->f = d[5];
    return true;
}

static JSValue new_dommatrix(JSContext *ctx, Mat m) {
    JSValue g = JS_GetGlobalObject(ctx);
    JSValue C = JS_GetPropertyStr(ctx, g, "DOMMatrix");
    JS_FreeValue(ctx, g);
    JSValue arr = JS_NewArray(ctx);
    double d[6] = { m.a, m.b, m.c, m.d, m.e, m.f };
    for (int i = 0; i < 6; i++) JS_SetPropertyUint32(ctx, arr, i, JS_NewFloat64(ctx, d[i]));
    JSValue r = JS_CallConstructor(ctx, C, 1, &arr);
    JS_FreeValue(ctx, arr); JS_FreeValue(ctx, C);
    return r;
}

static Pixmap *bitmap_pixmap(JSContext *ctx, JSValueConst v) {
    BitmapData *b = JS_GetOpaque(v, CLS_BITMAP);
    return b ? b->pm : NULL;
}

/* resolve a CanvasImageSource to a pixmap (borrowed) */
static Pixmap *source_pixmap(JSContext *ctx, JSValueConst v) {
    if (!JS_IsObject(v)) return NULL;
    CanvasData *cd = JS_GetOpaque(v, CLS_CANVAS);
    if (cd) return cd->pm;
    Pixmap *pm = bitmap_pixmap(ctx, v);
    if (pm) return pm;
    JSValue bm = JS_GetPropertyStr(ctx, v, "_bitmap");
    pm = JS_IsObject(bm) ? bitmap_pixmap(ctx, bm) : NULL;
    JS_FreeValue(ctx, bm);
    return pm;
}

static JSValue new_bitmap(JSContext *ctx, Pixmap *pm /* takes ownership */) {
    JSValue o = JS_NewObjectProtoClass(ctx, g_proto_bitmap, CLS_BITMAP);
    BitmapData *b = calloc(1, sizeof *b); b->pm = pm;
    JS_SetOpaque(o, b);
    return o;
}

/* ------------------------------------------------------------------ */
/* ImageBitmap                                                          */
/* ------------------------------------------------------------------ */

static void bitmap_finalizer(JSRuntime *rt, JSValue v) {
    BitmapData *b = JS_GetOpaque(v, CLS_BITMAP);
    if (b) { pixmap_release(b->pm); free(b); }
}
static JSValue bitmap_get(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv, int magic) {
    BitmapData *b = JS_GetOpaque2(ctx, t, CLS_BITMAP); if (!b) return JS_EXCEPTION;
    return JS_NewInt32(ctx, b->pm ? (magic ? b->pm->h : b->pm->w) : 0);
}
static JSValue bitmap_close(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    BitmapData *b = JS_GetOpaque2(ctx, t, CLS_BITMAP); if (!b) return JS_EXCEPTION;
    pixmap_release(b->pm); b->pm = pixmap_new(0, 0);
    return JS_UNDEFINED;
}

/* __oni.decodeImage(bytes) -> ImageBitmap */
static JSValue n_decode_image(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    size_t off, blen, bpe, n; uint8_t *d;
    JSValue ab = JS_GetTypedArrayBuffer(ctx, argv[0], &off, &blen, &bpe);
    if (!JS_IsException(ab)) { size_t sz; d = JS_GetArrayBuffer(ctx, &sz, ab); JS_FreeValue(ctx, ab); if (d) d += off; n = blen; }
    else { JS_FreeValue(ctx, JS_GetException(ctx)); d = JS_GetArrayBuffer(ctx, &n, argv[0]); }
    if (!d) return JS_ThrowTypeError(ctx, "decodeImage: buffer expected");
    const char *err = NULL;
    Pixmap *pm = oni_decode_image(d, n, &err);
    if (!pm) return JS_ThrowTypeError(ctx, "cannot decode image: %s", err ? err : "unknown format");
    return new_bitmap(ctx, pm);
}

/* __oni.cropBitmap(source, sx, sy, sw, sh) -> ImageBitmap copy (all args after source optional) */
static JSValue n_crop_bitmap(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    Pixmap *src = source_pixmap(ctx, argv[0]);
    if (!src) return JS_ThrowTypeError(ctx, "unsupported image source");
    int r[4] = { 0, 0, src->w, src->h };
    if (argc >= 5) for (int i = 0; i < 4; i++) { double d; if (JS_ToFloat64(ctx, &d, argv[1 + i])) return JS_EXCEPTION; r[i] = (int)d; }
    if (r[2] < 0) { r[0] += r[2]; r[2] = -r[2]; }
    if (r[3] < 0) { r[1] += r[3]; r[3] = -r[3]; }
    if (r[2] == 0 || r[3] == 0) return throw_dom(ctx, "InvalidStateError", "empty source rectangle");
    Pixmap *pm = pixmap_new(r[2], r[3]);
    for (int y = 0; y < r[3]; y++) for (int x = 0; x < r[2]; x++) {
        int sx = r[0] + x, sy = r[1] + y;
        if (sx >= 0 && sy >= 0 && sx < src->w && sy < src->h) pm->px[(size_t)y * r[2] + x] = src->px[(size_t)sy * src->w + sx];
    }
    return new_bitmap(ctx, pm);
}

/* ------------------------------------------------------------------ */
/* CanvasGradient / CanvasPattern                                       */
/* ------------------------------------------------------------------ */

static void gradient_finalizer(JSRuntime *rt, JSValue v) { GradData *g = JS_GetOpaque(v, CLS_GRADIENT); if (g) { gradient_release(g->g); free(g); } }
static void pattern_finalizer(JSRuntime *rt, JSValue v) { PatData *p = JS_GetOpaque(v, CLS_PATTERN); if (p) { pattern_release(p->p); free(p); } }

static JSValue wrap_gradient(JSContext *ctx, Gradient *g /* retained by wrapper */) {
    JSValue o = JS_NewObjectProtoClass(ctx, g_proto_gradient, CLS_GRADIENT);
    GradData *d = calloc(1, sizeof *d); d->g = g; JS_SetOpaque(o, d);
    return o;
}
static JSValue wrap_pattern(JSContext *ctx, PatternData *p) {
    JSValue o = JS_NewObjectProtoClass(ctx, g_proto_pattern, CLS_PATTERN);
    PatData *d = calloc(1, sizeof *d); d->p = p; JS_SetOpaque(o, d);
    return o;
}

static JSValue grad_add_stop(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    GradData *g = JS_GetOpaque2(ctx, t, CLS_GRADIENT); if (!g) return JS_EXCEPTION;
    if (argc < 2) return JS_ThrowTypeError(ctx, "2 arguments required");
    double off; if (JS_ToFloat64(ctx, &off, argv[0])) return JS_EXCEPTION;
    if (!(off >= 0 && off <= 1)) return throw_dom(ctx, "IndexSizeError", "color stop offset must be between 0 and 1");
    const char *s = JS_ToCString(ctx, argv[1]); if (!s) return JS_EXCEPTION;
    ColorF c;
    bool ok = css_parse_color(s, &c);
    JS_FreeCString(ctx, s);
    if (!ok) return throw_dom(ctx, "SyntaxError", "invalid color");
    gradient_add_stop(g->g, (float)off, c);
    return JS_UNDEFINED;
}

static JSValue pat_set_transform(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    PatData *p = JS_GetOpaque2(ctx, t, CLS_PATTERN); if (!p) return JS_EXCEPTION;
    Mat m = mat_identity();
    if (argc > 0 && !JS_IsUndefined(argv[0]) && !read_matrix(ctx, argv[0], &m)) return JS_ThrowTypeError(ctx, "invalid matrix");
    p->p->transform = m;
    return JS_UNDEFINED;
}

/* ------------------------------------------------------------------ */
/* Path2D and shared path ops                                           */
/* ------------------------------------------------------------------ */

static void path2d_finalizer(JSRuntime *rt, JSValue v) { PathData *p = JS_GetOpaque(v, CLS_PATH2D); if (p) { path_free(&p->p); free(p); } }

static JSValue path2d_ctor(JSContext *ctx, JSValueConst new_target, int argc, JSValueConst *argv) {
    JSValue proto = JS_GetPropertyStr(ctx, new_target, "prototype");
    JSValue o = JS_NewObjectProtoClass(ctx, JS_IsObject(proto) ? proto : g_proto_path2d, CLS_PATH2D);
    JS_FreeValue(ctx, proto);
    if (JS_IsException(o)) return o;
    PathData *p = calloc(1, sizeof *p); path_init(&p->p);
    JS_SetOpaque(o, p);
    if (argc > 0 && !JS_IsUndefined(argv[0])) {
        PathData *src = JS_GetOpaque(argv[0], CLS_PATH2D);
        if (src) path_copy(&p->p, &src->p);
        else {
            const char *s = JS_ToCString(ctx, argv[0]);
            if (!s) { JS_FreeValue(ctx, o); return JS_EXCEPTION; }
            if (!path_from_svg(&p->p, s)) path_clear(&p->p); /* invalid data yields empty path */
            JS_FreeCString(ctx, s);
        }
    }
    return o;
}

/* The Path an op acts on: Path2D's own path, or the context's current default path. */
static Path *op_target(JSContext *ctx, JSValueConst t) {
    PathData *p = JS_GetOpaque(t, CLS_PATH2D);
    if (p) return &p->p;
    CtxData *c = JS_GetOpaque(t, CLS_CTX);
    if (c) return &c->c2d.path;
    JS_ThrowTypeError(ctx, "illegal invocation");
    return NULL;
}

enum { OP_MOVETO, OP_LINETO, OP_QUAD, OP_BEZIER, OP_ARC, OP_ARCTO, OP_ELLIPSE, OP_RECT, OP_ROUNDRECT, OP_CLOSE };

static bool parse_radius(JSContext *ctx, JSValueConst v, double *rx, double *ry, bool *err) {
    if (JS_IsObject(v)) {
        JSValue x = JS_GetPropertyStr(ctx, v, "x"), y = JS_GetPropertyStr(ctx, v, "y");
        double dx = 0, dy = 0;
        int r1 = JS_ToFloat64(ctx, &dx, x), r2 = JS_ToFloat64(ctx, &dy, y);
        JS_FreeValue(ctx, x); JS_FreeValue(ctx, y);
        if (r1 || r2) { *err = true; return false; }
        *rx = dx; *ry = dy;
    } else {
        double d; if (JS_ToFloat64(ctx, &d, v)) { *err = true; return false; }
        *rx = *ry = d;
    }
    return true;
}

static JSValue path_op(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv, int magic) {
    Path *p = op_target(ctx, t);
    if (!p) return JS_EXCEPTION;
    switch (magic) {
    case OP_CLOSE: path_close(p); return JS_UNDEFINED;
    case OP_MOVETO: { NUMS(2) path_move_to(p, a[0], a[1]); return JS_UNDEFINED; }
    case OP_LINETO: { NUMS(2) path_line_to(p, a[0], a[1]); return JS_UNDEFINED; }
    case OP_QUAD: { NUMS(4) path_quad_to(p, a[0], a[1], a[2], a[3]); return JS_UNDEFINED; }
    case OP_BEZIER: { NUMS(6) path_cubic_to(p, a[0], a[1], a[2], a[3], a[4], a[5]); return JS_UNDEFINED; }
    case OP_RECT: { NUMS(4) path_rect(p, a[0], a[1], a[2], a[3]); return JS_UNDEFINED; }
    case OP_ARC: {
        NUMS(5)
        bool ccw = argc > 5 && JS_ToBool(ctx, argv[5]);
        if (!path_arc(p, a[0], a[1], a[2], a[3], a[4], ccw)) return throw_dom(ctx, "IndexSizeError", "The radius provided is negative.");
        return JS_UNDEFINED; }
    case OP_ARCTO: {
        NUMS(5)
        if (!path_arc_to(p, a[0], a[1], a[2], a[3], a[4])) return throw_dom(ctx, "IndexSizeError", "The radius provided is negative.");
        return JS_UNDEFINED; }
    case OP_ELLIPSE: {
        NUMS(7)
        bool ccw = argc > 7 && JS_ToBool(ctx, argv[7]);
        if (a[2] < 0 || a[3] < 0) return throw_dom(ctx, "IndexSizeError", "The radius provided is negative.");
        path_ellipse(p, a[0], a[1], a[2], a[3], a[4], a[5], a[6], ccw);
        return JS_UNDEFINED; }
    case OP_ROUNDRECT: {
        NUMS(4)
        double R[8] = { 0 }; /* tl.x tl.y tr.x tr.y br.x br.y bl.x bl.y */
        if (argc > 4 && !JS_IsUndefined(argv[4])) {
            double rx[4] = { 0 }, ry[4] = { 0 }; int n = 0; bool err = false;
            if (JS_IsArray(argv[4])) {
                JSValue lenv = JS_GetPropertyStr(ctx, argv[4], "length"); uint32_t len = 0; JS_ToUint32(ctx, &len, lenv); JS_FreeValue(ctx, lenv);
                if (len < 1 || len > 4) return JS_ThrowRangeError(ctx, "radii must have 1 to 4 elements");
                for (uint32_t i = 0; i < len; i++) {
                    JSValue e = JS_GetPropertyUint32(ctx, argv[4], i);
                    bool ok = parse_radius(ctx, e, &rx[i], &ry[i], &err); JS_FreeValue(ctx, e);
                    if (!ok) return JS_EXCEPTION;
                }
                n = (int)len;
            } else { if (!parse_radius(ctx, argv[4], &rx[0], &ry[0], &err)) return JS_EXCEPTION; n = 1; }
            for (int i = 0; i < n; i++) {
                if (!isfinite(rx[i]) || !isfinite(ry[i])) return JS_UNDEFINED;
                if (rx[i] < 0 || ry[i] < 0) return JS_ThrowRangeError(ctx, "radius must be non-negative");
            }
            int idx[4][4] = { { 0, 0, 0, 0 }, { 0, 1, 0, 1 }, { 0, 1, 2, 1 }, { 0, 1, 2, 3 } }; /* tl tr br bl */
            for (int c = 0; c < 4; c++) { R[c * 2] = rx[idx[n - 1][c]]; R[c * 2 + 1] = ry[idx[n - 1][c]]; }
        }
        path_round_rect(p, a[0], a[1], a[2], a[3], R);
        return JS_UNDEFINED; }
    }
    return JS_UNDEFINED;
}

static JSValue path2d_add_path(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    PathData *d = JS_GetOpaque2(ctx, t, CLS_PATH2D); if (!d) return JS_EXCEPTION;
    PathData *s = argc > 0 ? JS_GetOpaque(argv[0], CLS_PATH2D) : NULL;
    if (!s) return JS_ThrowTypeError(ctx, "argument 1 is not a Path2D");
    Mat m = mat_identity();
    if (argc > 1 && !JS_IsUndefined(argv[1]) && !read_matrix(ctx, argv[1], &m)) return JS_ThrowTypeError(ctx, "invalid matrix");
    Path tmp; path_init(&tmp);
    path_copy(&tmp, &s->p);
    path_append(&d->p, &tmp, &m);
    path_free(&tmp);
    return JS_UNDEFINED;
}

/* ------------------------------------------------------------------ */
/* Canvas element                                                       */
/* ------------------------------------------------------------------ */

static void canvas_finalizer(JSRuntime *rt, JSValue v) {
    CanvasData *cd = JS_GetOpaque(v, CLS_CANVAS);
    if (!cd) return;
    JS_FreeValueRT(rt, cd->ctx_obj);
    pixmap_release(cd->pm);
    if (g_oni && g_oni->screen == cd) g_oni->screen = NULL;
    free(cd);
}
static void canvas_mark(JSRuntime *rt, JSValueConst v, JS_MarkFunc *mark) {
    CanvasData *cd = JS_GetOpaque(v, CLS_CANVAS);
    if (cd) JS_MarkValue(rt, cd->ctx_obj, mark);
}
static void ctx_finalizer(JSRuntime *rt, JSValue v) {
    CtxData *c = JS_GetOpaque(v, CLS_CTX);
    if (!c) return;
    JS_FreeValueRT(rt, c->canvas);
    c2d_free(&c->c2d);
    free(c);
}
static void ctx_mark(JSRuntime *rt, JSValueConst v, JS_MarkFunc *mark) {
    CtxData *c = JS_GetOpaque(v, CLS_CTX);
    if (c) JS_MarkValue(rt, c->canvas, mark);
}

static JSValue make_canvas(JSContext *ctx, JSValueConst proto, int w, int h, bool screen) {
    if (w < 0) w = 0; if (h < 0) h = 0;
    if (w > 32767) w = 32767; if (h > 32767) h = 32767;
    JSValue o = JS_NewObjectProtoClass(ctx, proto, CLS_CANVAS);
    if (JS_IsException(o)) return o;
    CanvasData *cd = calloc(1, sizeof *cd);
    cd->pm = pixmap_new(w, h);
    cd->ctx_obj = JS_UNDEFINED; cd->screen = screen;
    JS_SetOpaque(o, cd);
    return o;
}
JSValue js_canvas_new(JSContext *ctx, int w, int h, bool screen) { return make_canvas(ctx, g_proto_canvas, w, h, screen); }
CanvasData *js_canvas_data(JSValue v) { return JS_GetOpaque(v, CLS_CANVAS); }

static JSValue canvas_ctor(JSContext *ctx, JSValueConst new_target, int argc, JSValueConst *argv) {
    int32_t w = 300, h = 150;
    if (argc > 0 && !JS_IsUndefined(argv[0])) JS_ToInt32(ctx, &w, argv[0]);
    if (argc > 1 && !JS_IsUndefined(argv[1])) JS_ToInt32(ctx, &h, argv[1]);
    JSValue proto = JS_GetPropertyStr(ctx, new_target, "prototype");
    JSValue o = make_canvas(ctx, JS_IsObject(proto) ? proto : g_proto_canvas, w, h, false);
    JS_FreeValue(ctx, proto);
    return o;
}

static void canvas_resize(JSContext *ctx, CanvasData *cd, int w, int h) {
    if (w < 0) w = 0; if (h < 0) h = 0;
    if (w > 32767) w = 32767; if (h > 32767) h = 32767;
    Pixmap *pm = pixmap_new(w, h);
    if (!pm) return;
    if (cd->opaque) for (size_t i = 0; i < (size_t)w * h; i++) pm->px[i] = 0xFF000000u;
    if (!JS_IsUndefined(cd->ctx_obj)) {
        CtxData *c = JS_GetOpaque(cd->ctx_obj, CLS_CTX);
        if (c) c2d_set_pixmap(&c->c2d, pm);
    }
    pixmap_release(cd->pm);
    cd->pm = pm;
    pixmap_mark_dirty(pm, (IRect){ 0, 0, w, h });
    if (cd->screen && g_oni) oni_resize_window(g_oni, w, h);
}

static JSValue canvas_get_size(JSContext *ctx, JSValueConst t, int magic) {
    CanvasData *cd = JS_GetOpaque2(ctx, t, CLS_CANVAS); if (!cd) return JS_EXCEPTION;
    return JS_NewInt32(ctx, magic ? cd->pm->h : cd->pm->w);
}
static JSValue canvas_set_size(JSContext *ctx, JSValueConst t, JSValueConst val, int magic) {
    CanvasData *cd = JS_GetOpaque2(ctx, t, CLS_CANVAS); if (!cd) return JS_EXCEPTION;
    double d; if (JS_ToFloat64(ctx, &d, val)) return JS_EXCEPTION;
    int v = isfinite(d) ? (int)d : 0;
    canvas_resize(ctx, cd, magic ? cd->pm->w : v, magic ? v : cd->pm->h);
    return JS_UNDEFINED;
}

static JSValue canvas_get_context(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    CanvasData *cd = JS_GetOpaque2(ctx, t, CLS_CANVAS); if (!cd) return JS_EXCEPTION;
    const char *type = argc > 0 ? JS_ToCString(ctx, argv[0]) : NULL;
    if (!type) return JS_EXCEPTION;
    bool is2d = !strcmp(type, "2d");
    JS_FreeCString(ctx, type);
    if (!is2d) return JS_NULL;
    if (JS_IsUndefined(cd->ctx_obj)) {
        if (argc > 1 && JS_IsObject(argv[1])) {
            JSValue al = JS_GetPropertyStr(ctx, argv[1], "alpha");
            if (JS_IsBool(al) && !JS_ToBool(ctx, al)) {
                cd->opaque = true;
                for (size_t i = 0; i < (size_t)cd->pm->w * cd->pm->h; i++) cd->pm->px[i] = 0xFF000000u;
            }
            JS_FreeValue(ctx, al);
        }
        JSValue o = JS_NewObjectProtoClass(ctx, g_proto_ctx, CLS_CTX);
        CtxData *c = calloc(1, sizeof *c);
        c2d_init(&c->c2d, cd->pm);
        c->canvas = JS_DupValue(ctx, t);
        JS_SetOpaque(o, c);
        cd->ctx_obj = o;
        if (cd->screen && g_oni) oni_ensure_window(g_oni);
    }
    return JS_DupValue(ctx, cd->ctx_obj);
}

/* toDataURL / toBuffer */
static const char *mime_to_fmt(const char *mime, const char **out_mime) {
    if (mime && (!strcmp(mime, "image/jpeg") || !strcmp(mime, "image/jpg"))) { *out_mime = "image/jpeg"; return "jpeg"; }
    if (mime && !strcmp(mime, "image/bmp")) { *out_mime = "image/bmp"; return "bmp"; }
    *out_mime = "image/png"; return "png";
}
static JSValue canvas_encode(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv, int magic) {
    CanvasData *cd = JS_GetOpaque2(ctx, t, CLS_CANVAS); if (!cd) return JS_EXCEPTION;
    const char *mime = NULL;
    if (argc > 0 && JS_IsString(argv[0])) mime = JS_ToCString(ctx, argv[0]);
    double q = 0.92;
    if (argc > 1 && JS_IsNumber(argv[1])) { JS_ToFloat64(ctx, &q, argv[1]); if (!(q >= 0 && q <= 1)) q = 0.92; }
    const char *om; const char *fmt = mime_to_fmt(mime, &om);
    if (mime) JS_FreeCString(ctx, mime);
    if (cd->pm->w == 0 || cd->pm->h == 0) return magic ? JS_ThrowTypeError(ctx, "canvas is empty") : JS_NewString(ctx, "data:,");
    size_t n; uint8_t *d = oni_encode_image(cd->pm, fmt, (int)(q * 100), &n);
    if (!d) return JS_ThrowInternalError(ctx, "image encoding failed");
    JSValue r;
    if (magic) r = JS_NewArrayBufferCopy(ctx, d, n);
    else {
        char *b = oni_base64_encode(d, n);
        size_t L = strlen(b) + 40; char *s = malloc(L);
        snprintf(s, L, "data:%s;base64,%s", om, b);
        r = JS_NewString(ctx, s); free(s); free(b);
    }
    free(d);
    return r;
}

/* ------------------------------------------------------------------ */
/* Context: properties                                                  */
/* ------------------------------------------------------------------ */

#define CTHIS CtxData *cd = JS_GetOpaque2(ctx, t, CLS_CTX); if (!cd) return JS_EXCEPTION; Canvas2D *c = &cd->c2d; DrawState *st = &c->st; (void)st

enum { P_ALPHA, P_COMP, P_SMOOTH, P_SMOOTHQ, P_FILL, P_STROKE, P_SBLUR, P_SOX, P_SOY, P_SCOLOR, P_LW, P_CAP, P_JOIN,
       P_MITER, P_DASHOFF, P_FONT, P_TALIGN, P_TBASE, P_DIR, P_LSPACE, P_WSPACE, P_KERN, P_FILTER, P_CANVAS,
       P_STRETCH, P_VCAPS, P_TREND };

static const char *const ALIGN_N[] = { "start", "end", "left", "right", "center" };
static const char *const BASE_N[] = { "alphabetic", "top", "hanging", "middle", "ideographic", "bottom" };
static const char *const CAP_N[] = { "butt", "round", "square" };
static const char *const JOIN_N[] = { "miter", "round", "bevel" };
static const char *const DIR_N[] = { "ltr", "rtl", "inherit" };
static const char *const QUAL_N[] = { "low", "medium", "high" };

static int find_name(const char *const *names, int n, const char *s) { for (int i = 0; i < n; i++) if (!strcmp(names[i], s)) return i; return -1; }

static JSValue style_get(JSContext *ctx, const Style *s) {
    if (s->kind == 0) { char b[64]; css_color_to_string(s->color, b, sizeof b); return JS_NewString(ctx, b); }
    if (s->kind == 1) { gradient_retain(s->grad); return wrap_gradient(ctx, s->grad); }
    pattern_retain(s->pat); return wrap_pattern(ctx, s->pat);
}
static void style_set(JSContext *ctx, Style *s, JSValueConst v) {
    GradData *g = JS_IsObject(v) ? JS_GetOpaque(v, CLS_GRADIENT) : NULL;
    if (g) { style_set_gradient(s, g->g); return; }
    PatData *p = JS_IsObject(v) ? JS_GetOpaque(v, CLS_PATTERN) : NULL;
    if (p) { style_set_pattern(s, p->p); return; }
    const char *str = JS_ToCString(ctx, v);
    if (!str) { JS_FreeValue(ctx, JS_GetException(ctx)); return; }
    ColorF col;
    if (css_parse_color(str, &col)) style_set_color(s, col);
    JS_FreeCString(ctx, str);
}

static JSValue ctx_getprop(JSContext *ctx, JSValueConst t, int magic) {
    CTHIS;
    switch (magic) {
    case P_ALPHA: return JS_NewFloat64(ctx, st->global_alpha);
    case P_COMP: return JS_NewString(ctx, op_name(st->op));
    case P_SMOOTH: return JS_NewBool(ctx, st->smoothing);
    case P_SMOOTHQ: return JS_NewString(ctx, QUAL_N[st->smoothing_quality]);
    case P_FILL: return style_get(ctx, &st->fill);
    case P_STROKE: return style_get(ctx, &st->stroke);
    case P_SBLUR: return JS_NewFloat64(ctx, st->shadow_blur);
    case P_SOX: return JS_NewFloat64(ctx, st->shadow_ox);
    case P_SOY: return JS_NewFloat64(ctx, st->shadow_oy);
    case P_SCOLOR: { char b[64]; css_color_to_string(st->shadow_color, b, sizeof b); return JS_NewString(ctx, b); }
    case P_LW: return JS_NewFloat64(ctx, st->ss.width);
    case P_CAP: return JS_NewString(ctx, CAP_N[st->ss.cap]);
    case P_JOIN: return JS_NewString(ctx, JOIN_N[st->ss.join]);
    case P_MITER: return JS_NewFloat64(ctx, st->ss.miter_limit);
    case P_DASHOFF: return JS_NewFloat64(ctx, st->ss.dash_offset);
    case P_FONT: return JS_NewString(ctx, st->font_str);
    case P_TALIGN: return JS_NewString(ctx, ALIGN_N[st->text_align]);
    case P_TBASE: return JS_NewString(ctx, BASE_N[st->text_baseline]);
    case P_DIR: return JS_NewString(ctx, DIR_N[st->direction]);
    case P_LSPACE: { char b[32]; snprintf(b, sizeof b, "%gpx", st->letter_spacing); return JS_NewString(ctx, b); }
    case P_WSPACE: { char b[32]; snprintf(b, sizeof b, "%gpx", st->word_spacing); return JS_NewString(ctx, b); }
    case P_KERN: return JS_NewString(ctx, st->kerning ? "auto" : "none");
    case P_FILTER: return JS_NewString(ctx, st->filter);
    case P_CANVAS: return JS_DupValue(ctx, cd->canvas);
    case P_STRETCH: return JS_NewString(ctx, st->font_stretch);
    case P_VCAPS: return JS_NewString(ctx, st->variant_caps);
    case P_TREND: return JS_NewString(ctx, st->text_rendering);
    }
    return JS_UNDEFINED;
}

static JSValue ctx_setprop(JSContext *ctx, JSValueConst t, JSValueConst v, int magic) {
    CTHIS;
    double d; const char *s;
    switch (magic) {
    case P_ALPHA: if (JS_ToFloat64(ctx, &d, v)) return JS_EXCEPTION; if (d >= 0 && d <= 1) st->global_alpha = d; break;
    case P_FILL: style_set(ctx, &st->fill, v); break;
    case P_STROKE: style_set(ctx, &st->stroke, v); break;
    case P_SMOOTH: st->smoothing = JS_ToBool(ctx, v); break;
    case P_SBLUR: if (JS_ToFloat64(ctx, &d, v)) return JS_EXCEPTION; if (d >= 0 && isfinite(d)) st->shadow_blur = d; break;
    case P_SOX: if (JS_ToFloat64(ctx, &d, v)) return JS_EXCEPTION; if (isfinite(d)) st->shadow_ox = d; break;
    case P_SOY: if (JS_ToFloat64(ctx, &d, v)) return JS_EXCEPTION; if (isfinite(d)) st->shadow_oy = d; break;
    case P_LW: if (JS_ToFloat64(ctx, &d, v)) return JS_EXCEPTION; if (d > 0 && isfinite(d)) st->ss.width = d; break;
    case P_MITER: if (JS_ToFloat64(ctx, &d, v)) return JS_EXCEPTION; if (d > 0 && isfinite(d)) st->ss.miter_limit = d; break;
    case P_DASHOFF: if (JS_ToFloat64(ctx, &d, v)) return JS_EXCEPTION; if (isfinite(d)) st->ss.dash_offset = d; break;
    case P_LSPACE: case P_WSPACE: {
        s = JS_ToCString(ctx, v); if (!s) return JS_EXCEPTION;
        double px; char *end; px = strtod(s, &end);
        if (end != s && (!strcmp(end, "px") || !strcmp(end, "") )) { if (magic == P_LSPACE) st->letter_spacing = px; else st->word_spacing = px; }
        JS_FreeCString(ctx, s); break; }
    default:
        s = JS_ToCString(ctx, v); if (!s) return JS_EXCEPTION;
        switch (magic) {
        case P_COMP: { CompositeOp op; if (op_from_name(s, &op)) st->op = op; break; }
        case P_SMOOTHQ: { int i = find_name(QUAL_N, 3, s); if (i >= 0) st->smoothing_quality = i; break; }
        case P_SCOLOR: { ColorF col; if (css_parse_color(s, &col)) st->shadow_color = col; break; }
        case P_CAP: { int i = find_name(CAP_N, 3, s); if (i >= 0) st->ss.cap = i; break; }
        case P_JOIN: { int i = find_name(JOIN_N, 3, s); if (i >= 0) st->ss.join = i; break; }
        case P_FONT: c2d_set_font(c, s); break;
        case P_TALIGN: { int i = find_name(ALIGN_N, 5, s); if (i >= 0) st->text_align = i; break; }
        case P_TBASE: { int i = find_name(BASE_N, 6, s); if (i >= 0) st->text_baseline = i; break; }
        case P_DIR: { int i = find_name(DIR_N, 3, s); if (i >= 0) st->direction = i; break; }
        case P_KERN: if (!strcmp(s, "none")) st->kerning = false; else if (!strcmp(s, "auto") || !strcmp(s, "normal")) st->kerning = true; break;
        case P_FILTER: if (css_validate_filter(s)) { strncpy(st->filter, s, sizeof st->filter - 1); st->filter[sizeof st->filter - 1] = 0; } break;
        case P_STRETCH: strncpy(st->font_stretch, s, sizeof st->font_stretch - 1); st->font_stretch[sizeof st->font_stretch - 1] = 0; break;
        case P_VCAPS: strncpy(st->variant_caps, s, sizeof st->variant_caps - 1); st->variant_caps[sizeof st->variant_caps - 1] = 0; break;
        case P_TREND: strncpy(st->text_rendering, s, sizeof st->text_rendering - 1); st->text_rendering[sizeof st->text_rendering - 1] = 0; break;
        }
        JS_FreeCString(ctx, s);
    }
    return JS_UNDEFINED;
}

/* ------------------------------------------------------------------ */
/* Context: state and transform                                         */
/* ------------------------------------------------------------------ */

/* Keep the current path anchored to the same device geometry when the CTM changes. */
static void set_ctm(Canvas2D *c, Mat n) {
    Mat old = c->st.ctm;
    c->st.ctm = n;
    if (!path_is_empty(&c->path)) {
        /* new user-space point = n^-1 * (old * old-user-space point) */
        Mat ninv;
        if (mat_invert(n, &ninv)) { Mat delta = mat_mul(ninv, old); path_transform(&c->path, &delta); }
        else path_clear(&c->path);
    }
}

static JSValue ctx_save(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { CTHIS; c2d_save(c); return JS_UNDEFINED; }
static JSValue ctx_restore(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    CTHIS;
    if (c->nstack == 0) return JS_UNDEFINED;
    Mat old = st->ctm;
    c2d_restore(c);
    Mat n = c->st.ctm; c->st.ctm = old;
    set_ctm(c, n);
    return JS_UNDEFINED;
}
static JSValue ctx_reset(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    CTHIS;
    c2d_reset(c);
    memset(c->pm->px, 0, (size_t)c->pm->w * c->pm->h * 4);
    pixmap_mark_dirty(c->pm, (IRect){ 0, 0, c->pm->w, c->pm->h });
    return JS_UNDEFINED;
}
static JSValue ctx_translate(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { CTHIS; NUMS(2) set_ctm(c, mat_mul(st->ctm, (Mat){ 1, 0, 0, 1, a[0], a[1] })); return JS_UNDEFINED; }
static JSValue ctx_scale(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { CTHIS; NUMS(2) set_ctm(c, mat_mul(st->ctm, (Mat){ a[0], 0, 0, a[1], 0, 0 })); return JS_UNDEFINED; }
static JSValue ctx_rotate(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    CTHIS; NUMS(1)
    set_ctm(c, mat_mul(st->ctm, (Mat){ cos(a[0]), sin(a[0]), -sin(a[0]), cos(a[0]), 0, 0 })); return JS_UNDEFINED;
}
static JSValue ctx_transform(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    CTHIS; NUMS(6) set_ctm(c, mat_mul(st->ctm, (Mat){ a[0], a[1], a[2], a[3], a[4], a[5] })); return JS_UNDEFINED;
}
static JSValue ctx_set_transform(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    CTHIS;
    Mat m;
    if (argc == 1 || (argc >= 1 && JS_IsObject(argv[0]))) {
        if (!read_matrix(ctx, argv[0], &m)) return JS_ThrowTypeError(ctx, "invalid matrix");
        if (!isfinite(m.a + m.b + m.c + m.d + m.e + m.f)) return JS_UNDEFINED;
    } else { NUMS(6) m = (Mat){ a[0], a[1], a[2], a[3], a[4], a[5] }; }
    set_ctm(c, m); return JS_UNDEFINED;
}
static JSValue ctx_reset_transform(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { CTHIS; set_ctm(c, mat_identity()); return JS_UNDEFINED; }
static JSValue ctx_get_transform(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { CTHIS; return new_dommatrix(ctx, st->ctm); }

static JSValue ctx_set_line_dash(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    CTHIS;
    if (argc < 1 || !JS_IsObject(argv[0])) return JS_ThrowTypeError(ctx, "sequence expected");
    JSValue lv = JS_GetPropertyStr(ctx, argv[0], "length"); uint32_t n = 0; JS_ToUint32(ctx, &n, lv); JS_FreeValue(ctx, lv);
    if (n > 32) n = 32;
    double d[64];
    for (uint32_t i = 0; i < n; i++) {
        JSValue e = JS_GetPropertyUint32(ctx, argv[0], i);
        int r = JS_ToFloat64(ctx, &d[i], e); JS_FreeValue(ctx, e);
        if (r) return JS_EXCEPTION;
        if (!isfinite(d[i]) || d[i] < 0) return JS_UNDEFINED;
    }
    if (n & 1) { for (uint32_t i = 0; i < n; i++) d[n + i] = d[i]; n *= 2; if (n > 32) n = 32; }
    c2d_set_line_dash(c, d, (int)n);
    return JS_UNDEFINED;
}
static JSValue ctx_get_line_dash(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    CTHIS;
    JSValue a = JS_NewArray(ctx);
    for (int i = 0; i < st->line_dash_n; i++) JS_SetPropertyUint32(ctx, a, i, JS_NewFloat64(ctx, st->line_dash_set[i]));
    return a;
}

/* ------------------------------------------------------------------ */
/* Context: drawing                                                     */
/* ------------------------------------------------------------------ */

static JSValue ctx_rect_op(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv, int magic) {
    CTHIS; NUMS(4)
    if (magic == 0) c2d_fill_rect(c, a[0], a[1], a[2], a[3]);
    else if (magic == 1) c2d_stroke_rect(c, a[0], a[1], a[2], a[3]);
    else {
        if (c->nstack == 0 && st->clip.x0 == 0 && st->clip.y0 == 0 && st->clip.x1 == c->pm->w && st->clip.y1 == c->pm->h && !st->mask &&
            st->ctm.a == 1 && st->ctm.d == 1 && st->ctm.b == 0 && st->ctm.c == 0 && st->ctm.e == 0 && st->ctm.f == 0 &&
            a[0] <= 0 && a[1] <= 0 && a[0] + a[2] >= c->pm->w && a[1] + a[3] >= c->pm->h) {
            memset(c->pm->px, 0, (size_t)c->pm->w * c->pm->h * 4); /* fast full clear */
            pixmap_mark_dirty(c->pm, (IRect){ 0, 0, c->pm->w, c->pm->h });
        } else c2d_clear_rect(c, a[0], a[1], a[2], a[3]);
    }
    return JS_UNDEFINED;
}
static JSValue ctx_begin_path(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { CTHIS; path_clear(&c->path); return JS_UNDEFINED; }

/* fill/clip: ([path], [rule]) */
static JSValue ctx_path_paint(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv, int magic) {
    CTHIS;
    Path *p = &c->path; int rule = FILL_NONZERO; int ai = 0;
    if (argc > 0 && JS_IsObject(argv[0])) { PathData *pd = JS_GetOpaque(argv[0], CLS_PATH2D); if (!pd) return JS_ThrowTypeError(ctx, "argument 1 is not a Path2D"); p = &pd->p; ai = 1; }
    if (magic != 1 && argc > ai) {
        const char *s = JS_ToCString(ctx, argv[ai]); if (!s) return JS_EXCEPTION;
        if (!strcmp(s, "evenodd")) rule = FILL_EVENODD; else if (strcmp(s, "nonzero")) { JS_FreeCString(ctx, s); return JS_ThrowTypeError(ctx, "invalid fill rule"); }
        JS_FreeCString(ctx, s);
    }
    if (magic == 0) c2d_fill_path(c, p, rule);
    else if (magic == 1) c2d_stroke_path(c, p);
    else c2d_clip_path(c, p, rule);
    return JS_UNDEFINED;
}

static JSValue ctx_is_point(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv, int magic) {
    CTHIS;
    Path *p = &c->path; int ai = 0;
    if (argc > 0 && JS_IsObject(argv[0])) { PathData *pd = JS_GetOpaque(argv[0], CLS_PATH2D); if (!pd) return JS_ThrowTypeError(ctx, "argument 1 is not a Path2D"); p = &pd->p; ai = 1; }
    if (argc < ai + 2) return JS_ThrowTypeError(ctx, "x and y required");
    double x, y;
    if (JS_ToFloat64(ctx, &x, argv[ai]) || JS_ToFloat64(ctx, &y, argv[ai + 1])) return JS_EXCEPTION;
    if (!isfinite(x) || !isfinite(y)) return JS_FALSE;
    int rule = FILL_NONZERO;
    if (magic == 0 && argc > ai + 2) { const char *s = JS_ToCString(ctx, argv[ai + 2]); if (s) { if (!strcmp(s, "evenodd")) rule = FILL_EVENODD; JS_FreeCString(ctx, s); } }
    return JS_NewBool(ctx, magic == 0 ? c2d_point_in_path(c, p, x, y, rule) : c2d_point_in_stroke(c, p, x, y));
}

static JSValue ctx_create_gradient(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv, int magic) {
    CTHIS;
    int n = magic == 0 ? 4 : magic == 1 ? 6 : 3;
    double a[6]; int r = get_nums(ctx, argc, argv, n, a);
    if (r < 0) return JS_EXCEPTION;
    if (r == 0) return JS_ThrowTypeError(ctx, "non-finite value in gradient arguments");
    double v[6];
    if (magic == 0) memcpy(v, a, 4 * sizeof(double));
    else if (magic == 1) {
        if (a[2] < 0 || a[5] < 0) return throw_dom(ctx, "IndexSizeError", "The radius provided is negative.");
        memcpy(v, a, 6 * sizeof(double));
    } else { v[0] = a[1]; v[1] = a[2]; v[2] = a[0]; }
    Gradient *g = gradient_new(magic == 0 ? GRAD_LINEAR : magic == 1 ? GRAD_RADIAL : GRAD_CONIC, v);
    return wrap_gradient(ctx, g);
}

static JSValue ctx_create_pattern(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    CTHIS;
    if (argc < 1) return JS_ThrowTypeError(ctx, "2 arguments required");
    Pixmap *src = source_pixmap(ctx, argv[0]);
    if (!src) return JS_ThrowTypeError(ctx, "The provided value is not of a supported image type");
    int rep = REPEAT_XY;
    if (argc > 1 && !JS_IsNull(argv[1]) && !JS_IsUndefined(argv[1])) {
        const char *s = JS_ToCString(ctx, argv[1]); if (!s) return JS_EXCEPTION;
        if (!*s || !strcmp(s, "repeat")) rep = REPEAT_XY; else if (!strcmp(s, "repeat-x")) rep = REPEAT_X;
        else if (!strcmp(s, "repeat-y")) rep = REPEAT_Y; else if (!strcmp(s, "no-repeat")) rep = REPEAT_NONE;
        else { JS_FreeCString(ctx, s); return throw_dom(ctx, "SyntaxError", "invalid repetition"); }
        JS_FreeCString(ctx, s);
    }
    Pixmap *snap = pixmap_clone(src); /* snapshot: later drawing on the source must not change the pattern */
    PatternData *pd = pattern_new(snap, rep);
    pixmap_release(snap);
    return wrap_pattern(ctx, pd);
}

static JSValue ctx_draw_image(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    CTHIS;
    if (argc < 3) return JS_ThrowTypeError(ctx, "at least 3 arguments required");
    Pixmap *src = source_pixmap(ctx, argv[0]);
    if (!src) return JS_ThrowTypeError(ctx, "The provided value is not of type 'CanvasImageSource'");
    if (argc != 3 && argc != 5 && argc != 9) return JS_ThrowTypeError(ctx, "invalid number of arguments");
    double a[8]; int n = argc - 1;
    int r = get_nums(ctx, argc - 1, argv + 1, n, a);
    if (r < 0) return JS_EXCEPTION;
    if (r == 0 || src->w == 0 || src->h == 0) return JS_UNDEFINED;
    Pixmap *tmp = NULL;
    if (src == c->pm) { tmp = pixmap_clone(src); src = tmp; }  /* drawing a canvas onto itself */
    if (argc == 3) c2d_draw_image(c, src, 0, 0, src->w, src->h, a[0], a[1], src->w, src->h);
    else if (argc == 5) c2d_draw_image(c, src, 0, 0, src->w, src->h, a[0], a[1], a[2], a[3]);
    else c2d_draw_image(c, src, a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7]);
    if (tmp) pixmap_release(tmp);
    return JS_UNDEFINED;
}

/* ---- text ---- */
static JSValue ctx_text(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv, int magic) {
    CTHIS;
    if (argc < 3) return JS_ThrowTypeError(ctx, "3 arguments required");
    const char *s = JS_ToCString(ctx, argv[0]); if (!s) return JS_EXCEPTION;
    double x, y, mw = 0;
    if (JS_ToFloat64(ctx, &x, argv[1]) || JS_ToFloat64(ctx, &y, argv[2])) { JS_FreeCString(ctx, s); return JS_EXCEPTION; }
    if (argc > 3 && !JS_IsUndefined(argv[3])) { if (JS_ToFloat64(ctx, &mw, argv[3])) { JS_FreeCString(ctx, s); return JS_EXCEPTION; } if (!(mw > 0)) { JS_FreeCString(ctx, s); return JS_UNDEFINED; } }
    c2d_fill_text(c, s, x, y, mw, magic == 1);
    JS_FreeCString(ctx, s);
    return JS_UNDEFINED;
}
static JSValue ctx_measure_text(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    CTHIS;
    if (argc < 1) return JS_ThrowTypeError(ctx, "1 argument required");
    const char *s = JS_ToCString(ctx, argv[0]); if (!s) return JS_EXCEPTION;
    TextMetrics m; c2d_measure_text(c, s, &m);
    JS_FreeCString(ctx, s);
    double w = m.width; int al = st->text_align;
    if (al == 0) al = st->direction == 1 ? 3 : 2; else if (al == 1) al = st->direction == 1 ? 2 : 3;
    double shift = al == 3 ? w : al == 4 ? w / 2 : 0; /* origin offset relative to start of text */
    JSValue o = JS_NewObject(ctx);
#define SETP(n, v) JS_SetPropertyStr(ctx, o, n, JS_NewFloat64(ctx, v))
    SETP("width", w);
    SETP("actualBoundingBoxLeft", m.left + shift); SETP("actualBoundingBoxRight", m.right - shift);
    SETP("actualBoundingBoxAscent", m.ascent); SETP("actualBoundingBoxDescent", m.descent);
    SETP("fontBoundingBoxAscent", m.font_ascent); SETP("fontBoundingBoxDescent", m.font_descent);
    SETP("emHeightAscent", m.em_ascent); SETP("emHeightDescent", m.em_descent);
    SETP("hangingBaseline", m.hanging); SETP("alphabeticBaseline", 0); SETP("ideographicBaseline", m.ideographic);
#undef SETP
    return o;
}

/* ---- ImageData ---- */
static JSValue make_imagedata(JSContext *ctx, int w, int h) {
    JSValue g = JS_GetGlobalObject(ctx);
    JSValue C = JS_GetPropertyStr(ctx, g, "ImageData");
    JS_FreeValue(ctx, g);
    JSValue a[2] = { JS_NewInt32(ctx, w), JS_NewInt32(ctx, h) };
    JSValue r = JS_CallConstructor(ctx, C, 2, a);
    JS_FreeValue(ctx, C);
    return r;
}
static uint8_t *imagedata_bytes(JSContext *ctx, JSValueConst im, int *w, int *h, size_t *len) {
    JSValue dv = JS_GetPropertyStr(ctx, im, "data"), wv = JS_GetPropertyStr(ctx, im, "width"), hv = JS_GetPropertyStr(ctx, im, "height");
    uint8_t *p = NULL;
    int32_t iw = 0, ih = 0;
    JS_ToInt32(ctx, &iw, wv); JS_ToInt32(ctx, &ih, hv);
    size_t off, bl, bpe;
    JSValue ab = JS_GetTypedArrayBuffer(ctx, dv, &off, &bl, &bpe);
    if (!JS_IsException(ab)) { size_t sz; p = JS_GetArrayBuffer(ctx, &sz, ab); if (p) p += off; *len = bl; JS_FreeValue(ctx, ab); }
    else JS_FreeValue(ctx, JS_GetException(ctx));
    JS_FreeValue(ctx, dv); JS_FreeValue(ctx, wv); JS_FreeValue(ctx, hv);
    *w = iw; *h = ih;
    return p; /* typed array stays alive via `im` */
}

static JSValue ctx_get_image_data(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    CTHIS; NUMS(4)
    int sx = (int)floor(a[0]), sy = (int)floor(a[1]), sw = (int)trunc(a[2]), sh = (int)trunc(a[3]);
    if (sw == 0 || sh == 0) return throw_dom(ctx, "IndexSizeError", "The source width/height is 0.");
    if (sw < 0) { sx += sw; sw = -sw; }
    if (sh < 0) { sy += sh; sh = -sh; }
    if ((double)sw * sh > 268435456.0) return throw_dom(ctx, "IndexSizeError", "image too large");
    JSValue im = make_imagedata(ctx, sw, sh);
    if (JS_IsException(im)) return im;
    int w, h; size_t len;
    uint8_t *p = imagedata_bytes(ctx, im, &w, &h, &len);
    if (p && len >= (size_t)sw * sh * 4) pixmap_read_straight(c->pm, sx, sy, sw, sh, p);
    return im;
}
static JSValue ctx_put_image_data(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    CTHIS;
    if (argc < 3 || !JS_IsObject(argv[0])) return JS_ThrowTypeError(ctx, "invalid arguments");
    int w, h; size_t len;
    uint8_t *p = imagedata_bytes(ctx, argv[0], &w, &h, &len);
    if (!p || w <= 0 || h <= 0 || len < (size_t)w * h * 4) return JS_ThrowTypeError(ctx, "argument 1 is not an ImageData");
    double d[6] = { 0, 0, 0, 0, w, h };
    if (argc >= 7) { int r = get_nums(ctx, 6, argv + 1, 6, d); if (r < 0) return JS_EXCEPTION; if (r == 0) return JS_UNDEFINED; }
    else { int r = get_nums(ctx, 2, argv + 1, 2, d); if (r < 0) return JS_EXCEPTION; if (r == 0) return JS_UNDEFINED; d[2] = 0; d[3] = 0; d[4] = w; d[5] = h; }
    double dx = d[0], dy = d[1], rx = d[2], ry = d[3], rw = d[4], rh = d[5];
    if (rw < 0) { rx += rw; rw = -rw; } if (rh < 0) { ry += rh; rh = -rh; }
    if (rx < 0) { rw += rx; rx = 0; } if (ry < 0) { rh += ry; ry = 0; }
    if (rx + rw > w) rw = w - rx; if (ry + rh > h) rh = h - ry;
    if (rw <= 0 || rh <= 0) return JS_UNDEFINED;
    int ix = (int)rx, iy = (int)ry, iw = (int)rw, ih = (int)rh;
    int ox = (int)floor(dx) + ix, oy = (int)floor(dy) + iy;
    for (int y = 0; y < ih; y++) {
        const uint8_t *row = p + ((size_t)(iy + y) * w + ix) * 4;
        pixmap_write_straight(c->pm, ox, oy + y, iw, 1, row, (IRect){ 0, 0, c->pm->w, c->pm->h });
    }
    return JS_UNDEFINED;
}
static JSValue ctx_create_image_data(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    CTHIS;
    if (argc >= 1 && JS_IsObject(argv[0])) {
        int w, h; size_t len; imagedata_bytes(ctx, argv[0], &w, &h, &len);
        return make_imagedata(ctx, w, h);
    }
    NUMS(2)
    int w = (int)trunc(a[0]), h = (int)trunc(a[1]);
    if (w == 0 || h == 0) return throw_dom(ctx, "IndexSizeError", "The source width/height is 0.");
    return make_imagedata(ctx, abs(w), abs(h));
}

static JSValue ctx_attrs(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    CTHIS;
    JSValue o = JS_NewObject(ctx);
    CanvasData *cvd = JS_GetOpaque(cd->canvas, CLS_CANVAS);
    JS_SetPropertyStr(ctx, o, "alpha", JS_NewBool(ctx, !(cvd && cvd->opaque)));
    JS_SetPropertyStr(ctx, o, "colorSpace", JS_NewString(ctx, "srgb"));
    JS_SetPropertyStr(ctx, o, "desynchronized", JS_FALSE);
    JS_SetPropertyStr(ctx, o, "willReadFrequently", JS_FALSE);
    return o;
}
static JSValue ctx_noop(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { return JS_UNDEFINED; }
static JSValue ctx_lost(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { return JS_FALSE; }

static JSValue illegal_ctor(JSContext *ctx, JSValueConst nt, int argc, JSValueConst *argv) { return JS_ThrowTypeError(ctx, "Illegal constructor"); }

/* ------------------------------------------------------------------ */
/* registration                                                         */
/* ------------------------------------------------------------------ */

#define G(n, magic) JS_CGETSET_MAGIC_DEF(n, ctx_getprop, ctx_setprop, magic)
#define M(n, len, f, magic) JS_CFUNC_MAGIC_DEF(n, len, f, magic)

static const JSCFunctionListEntry path_ops[] = {
    M("moveTo", 2, path_op, OP_MOVETO), M("lineTo", 2, path_op, OP_LINETO), M("quadraticCurveTo", 4, path_op, OP_QUAD),
    M("bezierCurveTo", 6, path_op, OP_BEZIER), M("arc", 5, path_op, OP_ARC), M("arcTo", 5, path_op, OP_ARCTO),
    M("ellipse", 7, path_op, OP_ELLIPSE), M("rect", 4, path_op, OP_RECT), M("roundRect", 4, path_op, OP_ROUNDRECT),
    M("closePath", 0, path_op, OP_CLOSE),
};

static const JSCFunctionListEntry ctx_funcs[] = {
    G("globalAlpha", P_ALPHA), G("globalCompositeOperation", P_COMP), G("imageSmoothingEnabled", P_SMOOTH), G("imageSmoothingQuality", P_SMOOTHQ),
    G("fillStyle", P_FILL), G("strokeStyle", P_STROKE), G("shadowBlur", P_SBLUR), G("shadowOffsetX", P_SOX), G("shadowOffsetY", P_SOY),
    G("shadowColor", P_SCOLOR), G("lineWidth", P_LW), G("lineCap", P_CAP), G("lineJoin", P_JOIN), G("miterLimit", P_MITER),
    G("lineDashOffset", P_DASHOFF), G("font", P_FONT), G("textAlign", P_TALIGN), G("textBaseline", P_TBASE), G("direction", P_DIR),
    G("letterSpacing", P_LSPACE), G("wordSpacing", P_WSPACE), G("fontKerning", P_KERN), G("filter", P_FILTER), G("fontStretch", P_STRETCH),
    G("fontVariantCaps", P_VCAPS), G("textRendering", P_TREND),
    JS_CGETSET_MAGIC_DEF("canvas", ctx_getprop, NULL, P_CANVAS),
    JS_CFUNC_DEF("save", 0, ctx_save), JS_CFUNC_DEF("restore", 0, ctx_restore), JS_CFUNC_DEF("reset", 0, ctx_reset),
    JS_CFUNC_DEF("isContextLost", 0, ctx_lost), JS_CFUNC_DEF("getContextAttributes", 0, ctx_attrs),
    JS_CFUNC_DEF("translate", 2, ctx_translate), JS_CFUNC_DEF("scale", 2, ctx_scale), JS_CFUNC_DEF("rotate", 1, ctx_rotate),
    JS_CFUNC_DEF("transform", 6, ctx_transform), JS_CFUNC_DEF("setTransform", 6, ctx_set_transform),
    JS_CFUNC_DEF("resetTransform", 0, ctx_reset_transform), JS_CFUNC_DEF("getTransform", 0, ctx_get_transform),
    JS_CFUNC_DEF("setLineDash", 1, ctx_set_line_dash), JS_CFUNC_DEF("getLineDash", 0, ctx_get_line_dash),
    M("fillRect", 4, ctx_rect_op, 0), M("strokeRect", 4, ctx_rect_op, 1), M("clearRect", 4, ctx_rect_op, 2),
    JS_CFUNC_DEF("beginPath", 0, ctx_begin_path),
    M("fill", 0, ctx_path_paint, 0), M("stroke", 0, ctx_path_paint, 1), M("clip", 0, ctx_path_paint, 2),
    M("isPointInPath", 2, ctx_is_point, 0), M("isPointInStroke", 2, ctx_is_point, 1),
    M("createLinearGradient", 4, ctx_create_gradient, 0), M("createRadialGradient", 6, ctx_create_gradient, 1),
    M("createConicGradient", 3, ctx_create_gradient, 2), JS_CFUNC_DEF("createPattern", 2, ctx_create_pattern),
    JS_CFUNC_DEF("drawImage", 3, ctx_draw_image),
    M("fillText", 3, ctx_text, 0), M("strokeText", 3, ctx_text, 1), JS_CFUNC_DEF("measureText", 1, ctx_measure_text),
    JS_CFUNC_DEF("getImageData", 4, ctx_get_image_data), JS_CFUNC_DEF("putImageData", 3, ctx_put_image_data),
    JS_CFUNC_DEF("createImageData", 1, ctx_create_image_data),
    JS_CFUNC_DEF("drawFocusIfNeeded", 1, ctx_noop), JS_CFUNC_DEF("scrollPathIntoView", 0, ctx_noop),
};

static const JSCFunctionListEntry canvas_funcs[] = {
    JS_CGETSET_MAGIC_DEF("width", canvas_get_size, canvas_set_size, 0), JS_CGETSET_MAGIC_DEF("height", canvas_get_size, canvas_set_size, 1),
    JS_CFUNC_DEF("getContext", 2, canvas_get_context),
    M("toDataURL", 0, canvas_encode, 0), M("toBuffer", 0, canvas_encode, 1),
};

/* __oni.registerFont(family, bytes, weight, italic) -> bool */
static JSValue n_register_font(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    if (argc < 4) return JS_ThrowTypeError(ctx, "4 arguments required");
    const char *fam = JS_ToCString(ctx, argv[0]); if (!fam) return JS_EXCEPTION;
    size_t off, blen, bpe, n = 0; uint8_t *d = NULL;
    JSValue ab = JS_GetTypedArrayBuffer(ctx, argv[1], &off, &blen, &bpe);
    if (!JS_IsException(ab)) { size_t sz; d = JS_GetArrayBuffer(ctx, &sz, ab); if (d) d += off; n = blen; JS_FreeValue(ctx, ab); }
    else { JS_FreeValue(ctx, JS_GetException(ctx)); d = JS_GetArrayBuffer(ctx, &n, argv[1]); }
    int32_t w = 400; JS_ToInt32(ctx, &w, argv[2]);
    bool italic = JS_ToBool(ctx, argv[3]);
    FontFace *f = d ? font_register(fam, w, italic, d, n, false) : NULL;
    JS_FreeCString(ctx, fam);
    return JS_NewBool(ctx, f != NULL);
}

static const JSCFunctionListEntry misc_natives[] = {
    JS_CFUNC_DEF("registerFont", 4, n_register_font),
    JS_CFUNC_DEF("decodeImage", 1, n_decode_image), JS_CFUNC_DEF("cropBitmap", 1, n_crop_bitmap),
};

static JSValue define_class(JSContext *ctx, JSValue global, JSClassID id, const char *name, JSClassFinalizer *fin, JSClassGCMark *mark,
                            JSCFunction *ctor, int nargs, JSValue *proto_out) {
    JSClassDef def = { 0 }; def.class_name = name; def.finalizer = fin; def.gc_mark = mark;
    JS_NewClass(JS_GetRuntime(ctx), id, &def);
    JSValue proto = JS_NewObject(ctx);
    JSValue C = JS_NewCFunction2(ctx, ctor, name, nargs, JS_CFUNC_constructor, 0);
    JS_SetConstructor(ctx, C, proto);
    JS_SetClassProto(ctx, id, JS_DupValue(ctx, proto));
    JS_SetPropertyStr(ctx, global, name, C);
    *proto_out = proto;
    return proto;
}

void js_canvas_init(JSContext *ctx, JSValue global) {
    JSRuntime *rt = JS_GetRuntime(ctx);
    JS_NewClassID(rt, &CLS_CANVAS); JS_NewClassID(rt, &CLS_CTX); JS_NewClassID(rt, &CLS_PATH2D);
    JS_NewClassID(rt, &CLS_GRADIENT); JS_NewClassID(rt, &CLS_PATTERN); JS_NewClassID(rt, &CLS_BITMAP);

    define_class(ctx, global, CLS_CANVAS, "HTMLCanvasElement", canvas_finalizer, canvas_mark, canvas_ctor, 2, &g_proto_canvas);
    JS_SetPropertyFunctionList(ctx, g_proto_canvas, canvas_funcs, sizeof canvas_funcs / sizeof canvas_funcs[0]);

    define_class(ctx, global, CLS_CTX, "CanvasRenderingContext2D", ctx_finalizer, ctx_mark, illegal_ctor, 0, &g_proto_ctx);
    JS_SetPropertyFunctionList(ctx, g_proto_ctx, ctx_funcs, sizeof ctx_funcs / sizeof ctx_funcs[0]);
    JS_SetPropertyFunctionList(ctx, g_proto_ctx, path_ops, sizeof path_ops / sizeof path_ops[0]);

    define_class(ctx, global, CLS_PATH2D, "Path2D", path2d_finalizer, NULL, path2d_ctor, 1, &g_proto_path2d);
    JS_SetPropertyFunctionList(ctx, g_proto_path2d, path_ops, sizeof path_ops / sizeof path_ops[0]);
    JS_SetPropertyStr(ctx, g_proto_path2d, "addPath", JS_NewCFunction(ctx, path2d_add_path, "addPath", 1));

    define_class(ctx, global, CLS_GRADIENT, "CanvasGradient", gradient_finalizer, NULL, illegal_ctor, 0, &g_proto_gradient);
    JS_SetPropertyStr(ctx, g_proto_gradient, "addColorStop", JS_NewCFunction(ctx, grad_add_stop, "addColorStop", 2));

    define_class(ctx, global, CLS_PATTERN, "CanvasPattern", pattern_finalizer, NULL, illegal_ctor, 0, &g_proto_pattern);
    JS_SetPropertyStr(ctx, g_proto_pattern, "setTransform", JS_NewCFunction(ctx, pat_set_transform, "setTransform", 1));

    define_class(ctx, global, CLS_BITMAP, "ImageBitmap", bitmap_finalizer, NULL, illegal_ctor, 0, &g_proto_bitmap);
    JS_SetPropertyStr(ctx, g_proto_bitmap, "close", JS_NewCFunction(ctx, bitmap_close, "close", 0));
    { static const char *dims[2] = { "width", "height" };
      for (int i = 0; i < 2; i++) {
        JSAtom at = JS_NewAtom(ctx, dims[i]);
        JS_DefinePropertyGetSet(ctx, g_proto_bitmap, at, JS_NewCFunctionMagic(ctx, (JSCFunctionMagic *)bitmap_get, dims[i], 0, JS_CFUNC_generic_magic, i),
                                JS_UNDEFINED, JS_PROP_CONFIGURABLE | JS_PROP_ENUMERABLE);
        JS_FreeAtom(ctx, at);
      } }

    JSValue n = JS_GetPropertyStr(ctx, global, "__oni");
    JS_SetPropertyFunctionList(ctx, n, misc_natives, sizeof misc_natives / sizeof misc_natives[0]);
    JS_FreeValue(ctx, n);
}

void js_canvas_shutdown(JSContext *ctx) {
    JSValue *p[] = { &g_proto_ctx, &g_proto_gradient, &g_proto_pattern, &g_proto_bitmap, &g_proto_path2d, &g_proto_canvas };
    for (size_t i = 0; i < sizeof p / sizeof p[0]; i++) { JS_FreeValue(ctx, *p[i]); *p[i] = JS_UNDEFINED; }
}
