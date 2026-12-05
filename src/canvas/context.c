#include "oni_canvas.h"
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

/* ================================================================== */
/* Styles / patterns                                                    */
/* ================================================================== */

PatternData *pattern_new(Pixmap *img, int repeat) {
    PatternData *p = calloc(1, sizeof *p);
    p->refs = 1; p->img = img; pixmap_retain(img); p->repeat = repeat; p->transform = mat_identity();
    return p;
}
void pattern_retain(PatternData *p) { if (p) p->refs++; }
void pattern_release(PatternData *p) {
    if (!p || --p->refs > 0) return;
    pixmap_release(p->img); free(p);
}

void style_release(Style *s) {
    gradient_release(s->grad); pattern_release(s->pat);
    s->grad = NULL; s->pat = NULL;
}
void style_set_color(Style *s, ColorF c) { style_release(s); s->kind = 0; s->color = c; }
void style_set_gradient(Style *s, Gradient *g) { Gradient *old = s->grad; gradient_retain(g); style_release(s); (void)old; s->kind = 1; s->grad = g; }
void style_set_pattern(Style *s, PatternData *p) { pattern_retain(p); style_release(s); s->kind = 2; s->pat = p; }
void style_copy(Style *dst, const Style *src) {
    Style tmp = *src;
    gradient_retain(tmp.grad); pattern_retain(tmp.pat);
    style_release(dst);
    *dst = tmp;
}

/* ================================================================== */
/* State                                                                */
/* ================================================================== */

static void state_defaults(DrawState *s, int w, int h) {
    memset(s, 0, sizeof *s);
    s->ctm = mat_identity();
    s->fill.kind = 0; s->fill.color = (ColorF){ 0, 0, 0, 1 };
    s->stroke.kind = 0; s->stroke.color = (ColorF){ 0, 0, 0, 1 };
    s->global_alpha = 1.0;
    s->op = OP_SOURCE_OVER;
    s->ss.width = 1; s->ss.miter_limit = 10; s->ss.cap = CAP_BUTT; s->ss.join = JOIN_MITER;
    s->shadow_color = (ColorF){ 0, 0, 0, 0 };
    s->smoothing = true; s->smoothing_quality = 0;
    s->clip = (IRect){ 0, 0, w, h };
    strcpy(s->font_str, "10px sans-serif");
    s->font.size = 10; s->font.weight = 400; strcpy(s->font.family, "sans-serif");
    s->kerning = true;
    strcpy(s->filter, "none");
    strcpy(s->font_stretch, "normal");
    strcpy(s->variant_caps, "normal");
    strcpy(s->text_rendering, "auto");
}

static void state_release(DrawState *s) {
    style_release(&s->fill); style_release(&s->stroke);
    clipmask_release(s->mask); s->mask = NULL;
}

static void state_copy(DrawState *dst, const DrawState *src) {
    *dst = *src;
    gradient_retain(dst->fill.grad); pattern_retain(dst->fill.pat);
    gradient_retain(dst->stroke.grad); pattern_retain(dst->stroke.pat);
    clipmask_retain(dst->mask);
    dst->ss.dash = dst->dashbuf;
}

void c2d_init(Canvas2D *c, Pixmap *pm) {
    memset(c, 0, sizeof *c);
    c->pm = pm; pixmap_retain(pm);
    state_defaults(&c->st, pm->w, pm->h);
    path_init(&c->path);
    blit_init(&c->blit);
    font_install_builtin();
}

void c2d_free(Canvas2D *c) {
    state_release(&c->st);
    for (int i = 0; i < c->nstack; i++) state_release(&c->stack[i]);
    free(c->stack);
    path_free(&c->path);
    blit_free(&c->blit);
    pixmap_release(c->pm);
    memset(c, 0, sizeof *c);
}

void c2d_reset(Canvas2D *c) {
    state_release(&c->st);
    for (int i = 0; i < c->nstack; i++) state_release(&c->stack[i]);
    c->nstack = 0;
    state_defaults(&c->st, c->pm->w, c->pm->h);
    path_clear(&c->path);
}

void c2d_set_pixmap(Canvas2D *c, Pixmap *pm) {
    pixmap_retain(pm); pixmap_release(c->pm); c->pm = pm;
    c2d_reset(c);
}

void c2d_save(Canvas2D *c) {
    if (c->nstack >= c->stackcap) { c->stackcap = c->stackcap ? c->stackcap * 2 : 8; c->stack = realloc(c->stack, c->stackcap * sizeof(DrawState)); }
    state_copy(&c->stack[c->nstack++], &c->st);
}

void c2d_restore(Canvas2D *c) {
    if (c->nstack == 0) return;
    state_release(&c->st);
    c->st = c->stack[--c->nstack];
    c->st.ss.dash = c->st.dashbuf;
}

void c2d_set_line_dash(Canvas2D *c, const double *d, int n) {
    if (n > 32) n = 32;
    memcpy(c->st.line_dash_set, d, n * sizeof(double));
    c->st.line_dash_n = n;
    memcpy(c->st.dashbuf, d, n * sizeof(double));
    c->st.ss.dash = c->st.dashbuf; c->st.ss.ndash = n;
}

/* ================================================================== */
/* Painting helpers                                                     */
/* ================================================================== */

static bool setup_paint(Canvas2D *c, const Style *s, Paint *p) {
    DrawState *st = &c->st;
    memset(p, 0, sizeof *p);
    p->smooth = st->smoothing;
    p->smooth_quality = st->smoothing_quality;
    if (s->kind == 0) { p->kind = PAINT_SOLID; p->solid = color_premul_u32(s->color); return true; }
    Mat inv;
    if (s->kind == 1) {
        if (!mat_invert(st->ctm, &inv)) return false;
        p->kind = PAINT_GRADIENT; p->grad = s->grad; p->inv = inv;
        return true;
    }
    Mat full = mat_mul(st->ctm, s->pat->transform);
    if (!mat_invert(full, &inv)) return false;
    p->kind = PAINT_IMAGE; p->img = s->pat->img; p->is_pattern = true; p->repeat = s->pat->repeat;
    p->src = (IRect){ 0, 0, s->pat->img->w, s->pat->img->h };
    p->inv = inv;
    return true;
}

static void begin_blit(Canvas2D *c, const Paint *p, Pixmap *dst, IRect clip, ClipMask *mask, uint8_t alpha, CompositeOp op) {
    BlitCtx *b = &c->blit;
    b->dst = dst; b->clip = clip; b->mask = mask; b->paint = *p; b->op = op; b->alpha = alpha;
    b->touched = (IRect){ 0, 0, 0, 0 };
}

static inline uint8_t alpha_u8(double a) { int v = (int)lround(a * 255.0); return (uint8_t)(v < 0 ? 0 : (v > 255 ? 255 : v)); }

static bool shadow_active(const DrawState *st) {
    return st->shadow_color.a > 0 && (st->shadow_blur > 0 || st->shadow_ox != 0 || st->shadow_oy != 0);
}

/* Render the shape with `paint` into a temporary layer, blur its alpha, and composite as shadow. */
static void draw_shadow(Canvas2D *c, const PolyList *dev, int rule, const Paint *paint) {
    DrawState *st = &c->st;
    double sigma = st->shadow_blur / 2.0;
    int pad = (int)ceil(sigma * 3.0) + 1;
    IRect sb = poly_ibounds(dev);
    if (irect_empty(sb)) return;
    int ox = (int)lround(st->shadow_ox), oy = (int)lround(st->shadow_oy);
    IRect M = { sb.x0 - pad, sb.y0 - pad, sb.x1 + pad, sb.y1 + pad };
    /* only the part that can land inside the canvas matters */
    IRect reach = { st->clip.x0 - ox - pad, st->clip.y0 - oy - pad, st->clip.x1 - ox + pad, st->clip.y1 - oy + pad };
    M = irect_isect(M, reach);
    if (irect_empty(M)) return;
    int mw = M.x1 - M.x0, mh = M.y1 - M.y0;
    if ((double)mw * mh > 64e6) return;
    Pixmap *layer = pixmap_new(mw, mh);
    if (!layer) return;

    PolyList sh; poly_init(&sh);
    for (int s = 0; s < dev->nsub; s++) {
        poly_begin(&sh);
        for (int i = dev->start[s]; i < poly_sub_end(dev, s); i++) poly_add(&sh, dev->xy[i * 2] - M.x0, dev->xy[i * 2 + 1] - M.y0);
        poly_end(&sh, true);
    }
    Paint p2 = *paint;
    Mat T = { 1, 0, 0, 1, (double)M.x0, (double)M.y0 };
    p2.inv = mat_mul(paint->inv, T);
    BlitCtx tb; blit_init(&tb);
    tb.dst = layer; tb.clip = (IRect){ 0, 0, mw, mh }; tb.paint = p2; tb.op = OP_SOURCE_OVER; tb.alpha = 255;
    raster_fill(&sh, rule, tb.clip, false, blit_row, &tb);
    blit_free(&tb); poly_free(&sh);

    uint8_t *a8 = malloc((size_t)mw * mh);
    if (!a8) { pixmap_release(layer); return; }
    for (size_t i = 0; i < (size_t)mw * mh; i++) a8[i] = (uint8_t)(layer->px[i] >> 24);
    pixmap_release(layer);
    blur_a8(a8, mw, mh, sigma);

    Paint sp; memset(&sp, 0, sizeof sp);
    sp.kind = PAINT_SOLID; sp.solid = color_premul_u32(st->shadow_color);
    begin_blit(c, &sp, c->pm, st->clip, st->mask, alpha_u8(st->global_alpha), st->op);
    for (int y = 0; y < mh; y++) blit_row(&c->blit, M.y0 + y + oy, M.x0 + ox, M.x1 + ox, a8 + (size_t)y * mw);
    pixmap_mark_dirty(c->pm, c->blit.touched);
    free(a8);
}

/* ================================================================== */
/* CSS Filters                                                          */
/* ================================================================== */

typedef enum {
    FLT_BLUR, FLT_BRIGHTNESS, FLT_CONTRAST, FLT_GRAYSCALE, FLT_SEPIA,
    FLT_INVERT, FLT_OPACITY, FLT_SATURATE, FLT_HUE_ROTATE, FLT_DROP_SHADOW
} FilterKind;

typedef struct {
    FilterKind kind;
    double v[3];
    ColorF col;
} FilterOp;

static const char *skip_ws(const char *s) { while (*s && isspace((unsigned char)*s)) s++; return s; }

static bool parse_num_unit(const char **sp, double *out, bool pct_to_ratio, bool *has_px) {
    const char *s = skip_ws(*sp);
    char *end;
    double v = strtod(s, &end);
    if (end == s || !isfinite(v)) return false;
    if (has_px) *has_px = false;
    if (*end == '%') { if (pct_to_ratio) v *= 0.01; end++; }
    else if (end[0] == 'p' && end[1] == 'x') { if (has_px) *has_px = true; end += 2; }
    *out = v; *sp = end;
    return true;
}

static bool parse_angle_deg(const char **sp, double *deg) {
    const char *s = skip_ws(*sp);
    char *end;
    double v = strtod(s, &end);
    if (end == s || !isfinite(v)) return false;
    if (!strncmp(end, "deg", 3)) { end += 3; }
    else if (!strncmp(end, "rad", 3)) { v = v * (180.0 / 3.14159265358979323846); end += 3; }
    else if (!strncmp(end, "turn", 4)) { v = v * 360.0; end += 4; }
    else if (!strncmp(end, "grad", 4)) { v = v * 0.9; end += 4; }
    *deg = v; *sp = end;
    return true;
}

static bool parse_filters(const char *s, FilterOp *ops, int max_ops, int *nops) {
    *nops = 0;
    if (!s) return false;
    s = skip_ws(s);
    if (!strcmp(s, "none") || *s == 0) return *s != 0;
    while (*s) {
        s = skip_ws(s);
        if (!*s) break;
        const char *lp = strchr(s, '(');
        if (!lp) return false;
        size_t fnlen = (size_t)(lp - s);
        while (fnlen > 0 && isspace((unsigned char)s[fnlen - 1])) fnlen--;
        /* find matching ')' respecting nested parens like rgb(...) */
        int depth = 1;
        const char *rp = lp + 1;
        while (*rp && depth > 0) {
            if (*rp == '(') depth++;
            else if (*rp == ')') depth--;
            if (depth > 0) rp++;
        }
        if (depth != 0) return false;
        char arg[256];
        size_t alen = (size_t)(rp - (lp + 1));
        if (alen >= sizeof arg) return false;
        memcpy(arg, lp + 1, alen); arg[alen] = 0;
        const char *ap = arg;
        FilterOp op; memset(&op, 0, sizeof op);
        if (fnlen == 4 && !strncmp(s, "blur", 4)) {
            op.kind = FLT_BLUR;
            if (!*skip_ws(ap)) op.v[0] = 0;
            else if (!parse_num_unit(&ap, &op.v[0], false, NULL) || op.v[0] < 0) return false;
        } else if (fnlen == 10 && !strncmp(s, "brightness", 10)) {
            op.kind = FLT_BRIGHTNESS;
            if (!parse_num_unit(&ap, &op.v[0], true, NULL) || op.v[0] < 0) return false;
        } else if (fnlen == 8 && !strncmp(s, "contrast", 8)) {
            op.kind = FLT_CONTRAST;
            if (!parse_num_unit(&ap, &op.v[0], true, NULL) || op.v[0] < 0) return false;
        } else if (fnlen == 9 && !strncmp(s, "grayscale", 9)) {
            op.kind = FLT_GRAYSCALE;
            if (!parse_num_unit(&ap, &op.v[0], true, NULL) || op.v[0] < 0) return false;
            if (op.v[0] > 1) op.v[0] = 1;
        } else if (fnlen == 5 && !strncmp(s, "sepia", 5)) {
            op.kind = FLT_SEPIA;
            if (!parse_num_unit(&ap, &op.v[0], true, NULL) || op.v[0] < 0) return false;
            if (op.v[0] > 1) op.v[0] = 1;
        } else if (fnlen == 6 && !strncmp(s, "invert", 6)) {
            op.kind = FLT_INVERT;
            if (!parse_num_unit(&ap, &op.v[0], true, NULL) || op.v[0] < 0) return false;
            if (op.v[0] > 1) op.v[0] = 1;
        } else if (fnlen == 7 && !strncmp(s, "opacity", 7)) {
            op.kind = FLT_OPACITY;
            if (!parse_num_unit(&ap, &op.v[0], true, NULL) || op.v[0] < 0) return false;
            if (op.v[0] > 1) op.v[0] = 1;
        } else if (fnlen == 8 && !strncmp(s, "saturate", 8)) {
            op.kind = FLT_SATURATE;
            if (!parse_num_unit(&ap, &op.v[0], true, NULL) || op.v[0] < 0) return false;
        } else if (fnlen == 10 && !strncmp(s, "hue-rotate", 10)) {
            op.kind = FLT_HUE_ROTATE;
            if (!*skip_ws(ap)) op.v[0] = 0;
            else if (!parse_angle_deg(&ap, &op.v[0])) return false;
        } else if (fnlen == 11 && !strncmp(s, "drop-shadow", 11)) {
            op.kind = FLT_DROP_SHADOW;
            op.col = (ColorF){ 0, 0, 0, 1 };
            if (!parse_num_unit(&ap, &op.v[0], false, NULL)) return false;
            if (!parse_num_unit(&ap, &op.v[1], false, NULL)) return false;
            const char *rest = skip_ws(ap);
            if (*rest && (isdigit((unsigned char)*rest) || *rest == '-' || *rest == '+' || *rest == '.')) {
                if (!parse_num_unit(&ap, &op.v[2], false, NULL) || op.v[2] < 0) return false;
                rest = skip_ws(ap);
            }
            if (*rest) {
                if (!css_parse_color(rest, &op.col)) return false;
            }
            ap = "";
        } else {
            return false;
        }
        if (fnlen != 11 && *skip_ws(ap) != 0) return false;
        if (*nops < max_ops) ops[(*nops)++] = op;
        s = rp + 1;
    }
    return *nops > 0;
}

bool css_validate_filter(const char *s) {
    FilterOp ops[16]; int n = 0;
    return parse_filters(s, ops, 16, &n);
}

static inline float clamp01(float v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }

static void apply_color_filter(Pixmap *pm, const FilterOp *op) {
    size_t n = (size_t)pm->w * pm->h;
    float p = (float)op->v[0];
    double rad = op->v[0] * (3.14159265358979323846 / 180.0);
    float cs = (float)cos(rad), sn = (float)sin(rad);
    for (size_t i = 0; i < n; i++) {
        uint32_t px = pm->px[i];
        uint8_t ua = (uint8_t)(px >> 24);
        if (ua == 0) continue;
        float a = ua / 255.0f;
        float inva = 1.0f / a;
        float r = (px & 255) / 255.0f * inva;
        float g = ((px >> 8) & 255) / 255.0f * inva;
        float b = ((px >> 16) & 255) / 255.0f * inva;
        switch (op->kind) {
        case FLT_BRIGHTNESS: r *= p; g *= p; b *= p; break;
        case FLT_CONTRAST:   r = (r - 0.5f) * p + 0.5f; g = (g - 0.5f) * p + 0.5f; b = (b - 0.5f) * p + 0.5f; break;
        case FLT_GRAYSCALE: {
            float l = 0.2126f * r + 0.7152f * g + 0.0722f * b;
            r = r * (1 - p) + l * p; g = g * (1 - p) + l * p; b = b * (1 - p) + l * p; break; }
        case FLT_SEPIA: {
            float sr = 0.393f * r + 0.769f * g + 0.189f * b;
            float sg = 0.349f * r + 0.686f * g + 0.168f * b;
            float sb = 0.272f * r + 0.534f * g + 0.131f * b;
            r = r * (1 - p) + sr * p; g = g * (1 - p) + sg * p; b = b * (1 - p) + sb * p; break; }
        case FLT_INVERT:     r = r * (1 - p) + (1 - r) * p; g = g * (1 - p) + (1 - g) * p; b = b * (1 - p) + (1 - b) * p; break;
        case FLT_OPACITY:    a *= p; break;
        case FLT_SATURATE: {
            float l = 0.2126f * r + 0.7152f * g + 0.0722f * b;
            r = l + (r - l) * p; g = l + (g - l) * p; b = l + (b - l) * p; break; }
        case FLT_HUE_ROTATE: {
            float nr = (0.213f + cs * 0.787f - sn * 0.213f) * r + (0.715f - cs * 0.715f - sn * 0.715f) * g + (0.072f - cs * 0.072f + sn * 0.928f) * b;
            float ng = (0.213f - cs * 0.213f + sn * 0.143f) * r + (0.715f + cs * 0.285f + sn * 0.140f) * g + (0.072f - cs * 0.072f - sn * 0.283f) * b;
            float nb = (0.213f - cs * 0.213f - sn * 0.787f) * r + (0.715f - cs * 0.715f + sn * 0.715f) * g + (0.072f + cs * 0.928f + sn * 0.072f) * b;
            r = nr; g = ng; b = nb; break; }
        default: break;
        }
        r = clamp01(r); g = clamp01(g); b = clamp01(b); a = clamp01(a);
        uint8_t oa = (uint8_t)lroundf(a * 255.0f);
        uint8_t or_ = (uint8_t)lroundf(r * a * 255.0f);
        uint8_t og = (uint8_t)lroundf(g * a * 255.0f);
        uint8_t ob = (uint8_t)lroundf(b * a * 255.0f);
        pm->px[i] = (uint32_t)or_ | ((uint32_t)og << 8) | ((uint32_t)ob << 16) | ((uint32_t)oa << 24);
    }
}

static void apply_blur_rgba(Pixmap *pm, double sigma) {
    if (sigma <= 0) return;
    size_t n = (size_t)pm->w * pm->h;
    uint8_t *ch = malloc(n);
    if (!ch) return;
    for (int shift = 0; shift <= 24; shift += 8) {
        for (size_t i = 0; i < n; i++) ch[i] = (uint8_t)((pm->px[i] >> shift) & 255);
        blur_a8(ch, pm->w, pm->h, sigma);
        uint32_t mask = ~(0xFFu << shift);
        for (size_t i = 0; i < n; i++) pm->px[i] = (pm->px[i] & mask) | ((uint32_t)ch[i] << shift);
    }
    free(ch);
}

static void apply_drop_shadow_filter(Pixmap *pm, const FilterOp *op) {
    int w = pm->w, h = pm->h;
    size_t n = (size_t)w * h;
    uint8_t *a8 = malloc(n);
    if (!a8) return;
    for (size_t i = 0; i < n; i++) a8[i] = (uint8_t)(pm->px[i] >> 24);
    if (op->v[2] > 0) blur_a8(a8, w, h, op->v[2] * 0.5);
    int ox = (int)lround(op->v[0]), oy = (int)lround(op->v[1]);
    uint32_t scol = color_premul_u32(op->col);
    uint8_t sr = scol & 255, sg = (scol >> 8) & 255, sb = (scol >> 16) & 255, sa = (scol >> 24) & 255;
    for (int y = 0; y < h; y++) {
        int sy = y - oy;
        for (int x = 0; x < w; x++) {
            int sx = x - ox;
            uint8_t sh_a = (sx >= 0 && sx < w && sy >= 0 && sy < h) ? a8[(size_t)sy * w + sx] : 0;
            uint32_t fg = pm->px[(size_t)y * w + x];
            uint32_t fga = fg >> 24;
            if (sh_a == 0 || fga == 255) continue;
            uint32_t da = (uint32_t)sa * sh_a / 255;
            uint32_t dr = (uint32_t)sr * sh_a / 255;
            uint32_t dg = (uint32_t)sg * sh_a / 255;
            uint32_t db = (uint32_t)sb * sh_a / 255;
            uint32_t inv = 255 - fga;
            uint32_t oa = fga + da * inv / 255;
            uint32_t or_ = (fg & 255) + dr * inv / 255;
            uint32_t og = ((fg >> 8) & 255) + dg * inv / 255;
            uint32_t ob = ((fg >> 16) & 255) + db * inv / 255;
            if (oa > 255) oa = 255; if (or_ > oa) or_ = oa; if (og > oa) og = oa; if (ob > oa) ob = oa;
            pm->px[(size_t)y * w + x] = or_ | (og << 8) | (ob << 16) | (oa << 24);
        }
    }
    free(a8);
}

static void fill_dev_filtered(Canvas2D *c, const PolyList *dev, int rule, const Paint *paint, const FilterOp *ops, int nops) {
    DrawState *st = &c->st;
    int pad = 2;
    for (int i = 0; i < nops; i++) {
        if (ops[i].kind == FLT_BLUR) pad += (int)ceil(ops[i].v[0] * 3.0) + 1;
        else if (ops[i].kind == FLT_DROP_SHADOW) {
            int sp = (int)ceil(ops[i].v[2] * 1.5) + (int)ceil(fabs(ops[i].v[0])) + (int)ceil(fabs(ops[i].v[1])) + 2;
            if (sp > pad) pad = sp;
        }
    }
    IRect sb = op_is_unbounded(st->op) ? st->clip : poly_ibounds(dev);
    if (irect_empty(sb)) return;
    IRect M = { sb.x0 - pad, sb.y0 - pad, sb.x1 + pad, sb.y1 + pad };
    IRect reach = { st->clip.x0 - pad, st->clip.y0 - pad, st->clip.x1 + pad, st->clip.y1 + pad };
    M = irect_isect(M, reach);
    if (irect_empty(M)) return;
    int mw = M.x1 - M.x0, mh = M.y1 - M.y0;
    if ((double)mw * mh > 64e6) return;

    Pixmap *layer = pixmap_new(mw, mh);
    if (!layer) return;
    PolyList sh; poly_init(&sh);
    for (int s = 0; s < dev->nsub; s++) {
        poly_begin(&sh);
        for (int i = dev->start[s]; i < poly_sub_end(dev, s); i++) poly_add(&sh, dev->xy[i * 2] - M.x0, dev->xy[i * 2 + 1] - M.y0);
        poly_end(&sh, true);
    }
    Paint p2 = *paint;
    Mat T = { 1, 0, 0, 1, (double)M.x0, (double)M.y0 };
    p2.inv = mat_mul(paint->inv, T);
    BlitCtx tb; blit_init(&tb);
    tb.dst = layer; tb.clip = (IRect){ 0, 0, mw, mh }; tb.paint = p2; tb.op = OP_SOURCE_OVER; tb.alpha = 255;
    raster_fill(&sh, rule, tb.clip, false, blit_row, &tb);
    blit_free(&tb); poly_free(&sh);

    for (int i = 0; i < nops; i++) {
        if (ops[i].kind == FLT_BLUR) apply_blur_rgba(layer, ops[i].v[0]);
        else if (ops[i].kind == FLT_DROP_SHADOW) apply_drop_shadow_filter(layer, &ops[i]);
        else apply_color_filter(layer, &ops[i]);
    }

    Paint ip; memset(&ip, 0, sizeof ip);
    ip.kind = PAINT_IMAGE; ip.img = layer; ip.src = (IRect){ 0, 0, mw, mh };
    ip.inv = (Mat){ 1, 0, 0, 1, -(double)M.x0, -(double)M.y0 };
    begin_blit(c, &ip, c->pm, st->clip, st->mask, alpha_u8(st->global_alpha), st->op);
    IRect rc = irect_isect(st->clip, M);
    if (!irect_empty(rc)) {
        int rw = rc.x1 - rc.x0;
        uint8_t *cov = malloc((size_t)rw);
        if (cov) {
            memset(cov, 255, (size_t)rw);
            for (int y = rc.y0; y < rc.y1; y++) blit_row(&c->blit, y, rc.x0, rc.x1, cov);
            free(cov);
        }
        pixmap_mark_dirty(c->pm, c->blit.touched);
    }
    pixmap_release(layer);
}

/* Fill device-space polygons with a paint, honoring clip/alpha/op/shadow/filter. */
static void fill_dev(Canvas2D *c, const PolyList *dev, int rule, const Paint *paint) {
    DrawState *st = &c->st;
    if (irect_empty(st->clip) || dev->nsub == 0) return;
    if (strcmp(st->filter, "none") != 0 && st->filter[0] != 0) {
        FilterOp ops[16]; int nops = 0;
        if (parse_filters(st->filter, ops, 16, &nops) && nops > 0) {
            if (shadow_active(st)) draw_shadow(c, dev, rule, paint);
            fill_dev_filtered(c, dev, rule, paint, ops, nops);
            return;
        }
    }
    if (shadow_active(st)) draw_shadow(c, dev, rule, paint);
    begin_blit(c, paint, c->pm, st->clip, st->mask, alpha_u8(st->global_alpha), st->op);
    IRect rc = st->clip;
    bool unb = op_is_unbounded(st->op);
    if (!unb) { rc = irect_isect(rc, poly_ibounds(dev)); if (irect_empty(rc)) return; }
    raster_fill(dev, rule, rc, unb, blit_row, &c->blit);
    pixmap_mark_dirty(c->pm, c->blit.touched);
}

static double flatten_tol(const Mat *m) {
    double s = mat_maxscale(*m);
    (void)s;
    return 0.08;
}

void c2d_fill_path(Canvas2D *c, const Path *p, int rule) {
    DrawState *st = &c->st;
    Paint paint;
    if (path_is_empty(p) || !setup_paint(c, &st->fill, &paint)) return;
    PolyList pl; poly_init(&pl);
    path_flatten(p, &st->ctm, flatten_tol(&st->ctm), &pl);
    fill_dev(c, &pl, rule, &paint);
    poly_free(&pl);
}

static void stroke_to_dev(Canvas2D *c, const Path *p, PolyList *dev) {
    DrawState *st = &c->st;
    PolyList flat, sp; poly_init(&flat); poly_init(&sp);
    double sc = mat_maxscale(st->ctm);
    if (sc <= 0) { poly_free(&flat); poly_free(&sp); return; }
    path_flatten(p, NULL, 0.08 / sc, &flat);
    StrokeStyle ss = st->ss;
    ss.dash = st->dashbuf; ss.ndash = st->line_dash_n; ss.dash_offset = st->ss.dash_offset;
    stroke_polys(&flat, &ss, sc, &sp);
    for (int s = 0; s < sp.nsub; s++) {
        poly_begin(dev);
        for (int i = sp.start[s]; i < poly_sub_end(&sp, s); i++) {
            double x, y; mat_apply(st->ctm, sp.xy[i * 2], sp.xy[i * 2 + 1], &x, &y);
            poly_add(dev, x, y);
        }
        poly_end(dev, true);
    }
    poly_free(&flat); poly_free(&sp);
}

void c2d_stroke_path(Canvas2D *c, const Path *p) {
    DrawState *st = &c->st;
    Paint paint;
    if (path_is_empty(p) || !setup_paint(c, &st->stroke, &paint)) return;
    PolyList dev; poly_init(&dev);
    stroke_to_dev(c, p, &dev);
    fill_dev(c, &dev, FILL_NONZERO, &paint);
    poly_free(&dev);
}

void c2d_fill_rect(Canvas2D *c, double x, double y, double w, double h) {
    if (!isfinite(x) || !isfinite(y) || !isfinite(w) || !isfinite(h) || w == 0 || h == 0) return;
    Path p; path_init(&p); path_rect(&p, x, y, w, h);
    c2d_fill_path(c, &p, FILL_NONZERO);
    path_free(&p);
}

void c2d_stroke_rect(Canvas2D *c, double x, double y, double w, double h) {
    if (!isfinite(x) || !isfinite(y) || !isfinite(w) || !isfinite(h)) return;
    if (w == 0 && h == 0) return;
    Path p; path_init(&p);
    if (w == 0 || h == 0) { path_move_to(&p, x, y); path_line_to(&p, x + w, y + h); }
    else path_rect(&p, x, y, w, h);
    c2d_stroke_path(c, &p);
    path_free(&p);
}

void c2d_clear_rect(Canvas2D *c, double x, double y, double w, double h) {
    DrawState *st = &c->st;
    if (!isfinite(x) || !isfinite(y) || !isfinite(w) || !isfinite(h) || w == 0 || h == 0) return;
    Path p; path_init(&p); path_rect(&p, x, y, w, h);
    PolyList pl; poly_init(&pl);
    path_flatten(&p, &st->ctm, 0.08, &pl);
    Paint paint; memset(&paint, 0, sizeof paint);
    paint.kind = PAINT_SOLID; paint.solid = 0xFF000000u;
    begin_blit(c, &paint, c->pm, st->clip, st->mask, 255, OP_DESTINATION_OUT);
    IRect rc = irect_isect(st->clip, poly_ibounds(&pl));
    if (!irect_empty(rc)) { raster_fill(&pl, FILL_NONZERO, rc, false, blit_row, &c->blit); pixmap_mark_dirty(c->pm, c->blit.touched); }
    poly_free(&pl); path_free(&p);
}

/* ================================================================== */
/* Clip                                                                 */
/* ================================================================== */

void c2d_clip_path(Canvas2D *c, const Path *p, int rule) {
    DrawState *st = &c->st;
    PolyList pl; poly_init(&pl);
    path_flatten(p, &st->ctm, 0.08, &pl);
    IRect b = poly_ibounds(&pl);
    IRect r = irect_isect(b, st->clip);
    if (pl.nsub == 0 || irect_empty(r)) { st->clip = (IRect){ 0, 0, 0, 0 }; poly_free(&pl); return; }

    /* axis-aligned pixel rect fast path */
    if (pl.nsub == 1 && (pl.npts == 4 || (pl.npts == 5 && pl.xy[0] == pl.xy[8] && pl.xy[1] == pl.xy[9]))) {
        const double *q = pl.xy; bool ok = true;
        for (int i = 0; i < 4 && ok; i++) {
            int j = (i + 1) % 4;
            bool hz = fabs(q[i * 2 + 1] - q[j * 2 + 1]) < 1e-9, vt = fabs(q[i * 2] - q[j * 2]) < 1e-9;
            if (!(hz || vt)) ok = false;
        }
        for (int i = 0; i < 4 && ok; i++) {
            double fx = q[i * 2] - floor(q[i * 2] + 0.5), fy = q[i * 2 + 1] - floor(q[i * 2 + 1] + 0.5);
            if (fabs(fx) > 1e-6 || fabs(fy) > 1e-6) ok = false;
        }
        if (ok) {
            IRect rr = { (int)lround(fmin(fmin(q[0], q[2]), fmin(q[4], q[6]))), (int)lround(fmin(fmin(q[1], q[3]), fmin(q[5], q[7]))),
                         (int)lround(fmax(fmax(q[0], q[2]), fmax(q[4], q[6]))), (int)lround(fmax(fmax(q[1], q[3]), fmax(q[5], q[7]))) };
            st->clip = irect_isect(st->clip, rr);
            poly_free(&pl);
            return;
        }
    }

    int w = r.x1 - r.x0, h = r.y1 - r.y0;
    ClipMask *m = calloc(1, sizeof *m);
    m->refs = 1; m->r = r; m->a = calloc((size_t)w * h, 1);
    MaskSink ms = { m->a, r };
    raster_fill(&pl, rule, r, false, masksink_row, &ms);
    if (st->mask) {
        const ClipMask *o = st->mask; int ow = o->r.x1 - o->r.x0;
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
            int ox = r.x0 + x - o->r.x0, oy = r.y0 + y - o->r.y0;
            uint32_t ov = (ox < 0 || oy < 0 || ox >= ow || oy >= o->r.y1 - o->r.y0) ? 0 : o->a[(size_t)oy * ow + ox];
            uint8_t *d = &m->a[(size_t)y * w + x];
            *d = (uint8_t)((*d * ov + 127) / 255);
        }
    }
    clipmask_release(st->mask);
    st->mask = m;
    st->clip = r;
    poly_free(&pl);
}

/* ================================================================== */
/* Hit testing                                                          */
/* ================================================================== */

static int winding_at(const PolyList *pl, double px, double py) {
    int wn = 0;
    for (int s = 0; s < pl->nsub; s++) {
        int a = pl->start[s], b = poly_sub_end(pl, s);
        if (b - a < 2) continue;
        for (int i = a; i < b; i++) {
            int j = i + 1 < b ? i + 1 : a;
            double x0 = pl->xy[i * 2], y0 = pl->xy[i * 2 + 1], x1 = pl->xy[j * 2], y1 = pl->xy[j * 2 + 1];
            if (y0 <= py) { if (y1 > py && (x1 - x0) * (py - y0) - (px - x0) * (y1 - y0) > 0) wn++; }
            else if (y1 <= py && (x1 - x0) * (py - y0) - (px - x0) * (y1 - y0) < 0) wn--;
        }
    }
    return wn;
}

bool c2d_point_in_path(Canvas2D *c, const Path *p, double x, double y, int rule) {
    PolyList pl; poly_init(&pl);
    path_flatten(p, &c->st.ctm, 0.05, &pl);
    int w = winding_at(&pl, x, y);
    poly_free(&pl);
    return rule == FILL_EVENODD ? (w & 1) != 0 : w != 0;
}

bool c2d_point_in_stroke(Canvas2D *c, const Path *p, double x, double y) {
    PolyList dev; poly_init(&dev);
    stroke_to_dev(c, p, &dev);
    int w = winding_at(&dev, x, y);
    poly_free(&dev);
    return w != 0;
}

/* ================================================================== */
/* Images                                                               */
/* ================================================================== */

void c2d_draw_image(Canvas2D *c, Pixmap *img, double sx, double sy, double sw, double sh,
                    double dx, double dy, double dw, double dh) {
    DrawState *st = &c->st;
    if (!img || img->w == 0 || img->h == 0) return;
    if (!isfinite(sx + sy + sw + sh + dx + dy + dw + dh) || sw == 0 || sh == 0 || dw == 0 || dh == 0) return;
    /* normalise negative source sizes */
    if (sw < 0) { sx += sw; sw = -sw; dx += dw; dw = -dw; }
    if (sh < 0) { sy += sh; sh = -sh; dy += dh; dh = -dh; }
    /* clip source rect to image, scale dest accordingly */
    double cx0 = fmax(sx, 0), cy0 = fmax(sy, 0), cx1 = fmin(sx + sw, img->w), cy1 = fmin(sy + sh, img->h);
    if (cx1 <= cx0 || cy1 <= cy0) return;
    double kx = dw / sw, ky = dh / sh;
    double ndx = dx + (cx0 - sx) * kx, ndy = dy + (cy0 - sy) * ky;
    double ndw = (cx1 - cx0) * kx, ndh = (cy1 - cy0) * ky;
    sx = cx0; sy = cy0; sw = cx1 - cx0; sh = cy1 - cy0; dx = ndx; dy = ndy; dw = ndw; dh = ndh;

    Mat inv;
    if (!mat_invert(st->ctm, &inv)) return;
    /* user -> image pixel */
    Mat u2i = { sw / dw, 0, 0, sh / dh, sx - dx * sw / dw, sy - dy * sh / dh };
    Paint paint; memset(&paint, 0, sizeof paint);
    paint.kind = PAINT_IMAGE; paint.img = img; paint.is_pattern = false;
    paint.src = (IRect){ (int)floor(sx + 1e-6), (int)floor(sy + 1e-6), (int)ceil(sx + sw - 1e-6), (int)ceil(sy + sh - 1e-6) };
    paint.src = irect_isect(paint.src, (IRect){ 0, 0, img->w, img->h });
    paint.smooth = st->smoothing;
    paint.smooth_quality = st->smoothing_quality;
    paint.inv = mat_mul(u2i, inv);
    /* snap: when the transform is a pure integer translation use nearest (fast path) */
    Path p; path_init(&p); path_rect(&p, dx, dy, dw, dh);
    PolyList pl; poly_init(&pl);
    path_flatten(&p, &st->ctm, 0.08, &pl);
    fill_dev(c, &pl, FILL_NONZERO, &paint);
    poly_free(&pl); path_free(&p);
}

/* ================================================================== */
/* Text                                                                 */
/* ================================================================== */

bool c2d_set_font(Canvas2D *c, const char *s) {
    CssFont f;
    if (!css_parse_font(s, &f)) return false;
    c->st.font = f;
    strncpy(c->st.font_str, s, sizeof c->st.font_str - 1);
    c->st.font_str[sizeof c->st.font_str - 1] = 0;
    return true;
}

void c2d_measure_text(Canvas2D *c, const char *utf8, TextMetrics *out) {
    DrawState *st = &c->st;
    FontFace *f = font_match(st->font.family, st->font.weight, st->font.italic);
    memset(out, 0, sizeof *out);
    if (!f) return;
    bool sc = st->font.small_caps || !strcmp(st->variant_caps, "small-caps");
    text_measure(f, st->font.size, utf8, st->letter_spacing, st->word_spacing, st->kerning, sc, out);
}

void c2d_fill_text(Canvas2D *c, const char *utf8, double x, double y, double max_width, bool stroke) {
    DrawState *st = &c->st;
    if (!isfinite(x) || !isfinite(y)) return;
    FontFace *f = font_match(st->font.family, st->font.weight, st->font.italic);
    if (!f) return;
    bool sc = st->font.small_caps || !strcmp(st->variant_caps, "small-caps");
    TextMetrics tm;
    text_measure(f, st->font.size, utf8, st->letter_spacing, st->word_spacing, st->kerning, sc, &tm);
    double ox = x, oy = y;
    int align = st->text_align;
    bool rtl = st->direction == 1;
    if (align == 0) align = rtl ? 3 : 2;      /* start */
    else if (align == 1) align = rtl ? 2 : 3; /* end */
    double xscale = 1;
    if (max_width > 0 && isfinite(max_width) && tm.width > max_width) xscale = max_width / tm.width;
    double w = tm.width * xscale;
    if (align == 3) ox -= w; else if (align == 4) ox -= w / 2;
    switch (st->text_baseline) {
    case 1: oy += tm.em_ascent; break;                       /* top */
    case 2: oy += tm.hanging; break;                          /* hanging */
    case 3: oy += (tm.em_ascent - tm.em_descent) / 2; break;  /* middle */
    case 4: oy -= tm.em_descent; break;                       /* ideographic */
    case 5: oy -= tm.em_descent; break;                       /* bottom */
    default: break;
    }
    Path p; path_init(&p);
    Path glyphs; path_init(&glyphs);
    text_to_path(f, st->font.size, utf8, 0, 0, st->letter_spacing, st->word_spacing, st->kerning, sc, &glyphs);
    Mat m = { xscale, 0, 0, 1, ox, oy };
    if (st->font.italic && !font_face_italic(f)) m.c = -0.2 * xscale; /* synthetic oblique */
    path_append(&p, &glyphs, &m);
    if (stroke) c2d_stroke_path(c, &p); else c2d_fill_path(c, &p, FILL_NONZERO);
    path_free(&glyphs); path_free(&p);
}
