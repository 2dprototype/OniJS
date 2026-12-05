#include "oni_canvas.h"
#include <stdlib.h>
#include <string.h>

/* ================================================================== */
/* Pixmap                                                               */
/* ================================================================== */

Pixmap *pixmap_new(int w, int h) {
    if (w < 0) w = 0;
    if (h < 0) h = 0;
    Pixmap *p = calloc(1, sizeof *p);
    if (!p) return NULL;
    p->w = w; p->h = h; p->refs = 1;
    size_t n = (size_t)w * (size_t)h;
    p->px = calloc(n ? n : 1, sizeof(uint32_t));
    if (!p->px) { free(p); return NULL; }
    p->dirty = (IRect){ 0, 0, 0, 0 };
    return p;
}

static inline uint32_t premul_px(uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    if (a == 255) return (uint32_t)r | ((uint32_t)g << 8) | ((uint32_t)b << 16) | 0xFF000000u;
    if (a == 0) return 0;
    uint32_t R = (r * a + 127) / 255, G = (g * a + 127) / 255, B = (b * a + 127) / 255;
    return R | (G << 8) | (B << 16) | ((uint32_t)a << 24);
}

Pixmap *pixmap_from_rgba(int w, int h, const uint8_t *s) {
    Pixmap *p = pixmap_new(w, h);
    if (!p) return NULL;
    size_t n = (size_t)w * h;
    for (size_t i = 0; i < n; i++) p->px[i] = premul_px(s[i * 4], s[i * 4 + 1], s[i * 4 + 2], s[i * 4 + 3]);
    return p;
}

Pixmap *pixmap_clone(const Pixmap *src) {
    Pixmap *p = pixmap_new(src->w, src->h);
    if (p) memcpy(p->px, src->px, (size_t)src->w * src->h * 4);
    return p;
}

void pixmap_retain(Pixmap *p) { if (p) p->refs++; }
void pixmap_release(Pixmap *p) {
    if (!p) return;
    if (--p->refs <= 0) { free(p->px); free(p); }
}

void pixmap_mark_dirty(Pixmap *p, IRect r) {
    r = irect_isect(r, (IRect){ 0, 0, p->w, p->h });
    if (irect_empty(r)) return;
    if (irect_empty(p->dirty)) { p->dirty = r; return; }
    if (r.x0 < p->dirty.x0) p->dirty.x0 = r.x0;
    if (r.y0 < p->dirty.y0) p->dirty.y0 = r.y0;
    if (r.x1 > p->dirty.x1) p->dirty.x1 = r.x1;
    if (r.y1 > p->dirty.y1) p->dirty.y1 = r.y1;
}
void pixmap_clear_dirty(Pixmap *p) { p->dirty = (IRect){ 0, 0, 0, 0 }; }

void pixmap_read_straight(const Pixmap *p, int x, int y, int w, int h, uint8_t *out) {
    for (int j = 0; j < h; j++) {
        int yy = y + j;
        for (int i = 0; i < w; i++) {
            int xx = x + i;
            uint8_t *o = out + ((size_t)j * w + i) * 4;
            if (xx < 0 || yy < 0 || xx >= p->w || yy >= p->h) { o[0] = o[1] = o[2] = o[3] = 0; continue; }
            uint32_t v = p->px[(size_t)yy * p->w + xx];
            uint32_t a = v >> 24;
            if (a == 255) { o[0] = v & 255; o[1] = (v >> 8) & 255; o[2] = (v >> 16) & 255; o[3] = 255; }
            else if (a == 0) { o[0] = o[1] = o[2] = o[3] = 0; }
            else {
                o[0] = (uint8_t)fmin(255, ((v & 255) * 255 + a / 2) / a);
                o[1] = (uint8_t)fmin(255, (((v >> 8) & 255) * 255 + a / 2) / a);
                o[2] = (uint8_t)fmin(255, (((v >> 16) & 255) * 255 + a / 2) / a);
                o[3] = (uint8_t)a;
            }
        }
    }
}

void pixmap_write_straight(Pixmap *p, int x, int y, int w, int h, const uint8_t *in, IRect clip) {
    IRect r = irect_isect(irect_isect(clip, (IRect){ 0, 0, p->w, p->h }), (IRect){ x, y, x + w, y + h });
    for (int yy = r.y0; yy < r.y1; yy++)
        for (int xx = r.x0; xx < r.x1; xx++) {
            const uint8_t *s = in + ((size_t)(yy - y) * w + (xx - x)) * 4;
            p->px[(size_t)yy * p->w + xx] = premul_px(s[0], s[1], s[2], s[3]);
        }
    pixmap_mark_dirty(p, r);
}

/* ================================================================== */
/* Exact-area scanline rasterizer                                       */
/*                                                                      */
/* For each pixel row we accumulate signed area contributions of every  */
/* edge crossing that row into a 1-D float array; a prefix sum of that  */
/* array yields exact per-pixel coverage (no supersampling).            */
/* ================================================================== */

typedef struct { float y0, y1, x0, dxdy, dir; int next; } Edge;

IRect poly_ibounds(const PolyList *pl) {
    if (pl->npts == 0) return (IRect){ 0, 0, 0, 0 };
    double minx = INFINITY, miny = INFINITY, maxx = -INFINITY, maxy = -INFINITY;
    for (int i = 0; i < pl->npts; i++) {
        double x = pl->xy[i * 2], y = pl->xy[i * 2 + 1];
        if (!isfinite(x) || !isfinite(y)) continue;
        if (x < minx) minx = x;
        if (x > maxx) maxx = x;
        if (y < miny) miny = y;
        if (y > maxy) maxy = y;
    }
    if (minx > maxx) return (IRect){ 0, 0, 0, 0 };
    const double L = 1e8;
    minx = fmax(minx, -L); miny = fmax(miny, -L); maxx = fmin(maxx, L); maxy = fmin(maxy, L);
    return (IRect){ (int)floor(minx), (int)floor(miny), (int)ceil(maxx), (int)ceil(maxy) };
}

static inline void acc_seg(float *a, int W, float x0, float x1, float d, int *tmin, int *tmax) {
    if (x0 > x1) { float t = x0; x0 = x1; x1 = t; }
    if (x1 <= 0) { a[0] += d; if (*tmin > 0) *tmin = 0; if (*tmax < 0) *tmax = 0; return; }
    if (x0 >= (float)W) return;
    if (x0 < 0) {
        float t = (0 - x0) / (x1 - x0);
        float dl = d * t;
        a[0] += dl; if (*tmin > 0) *tmin = 0; if (*tmax < 0) *tmax = 0;
        d -= dl; x0 = 0;
    }
    if (x1 > (float)W) {
        float t = (x1 - (float)W) / (x1 - x0);
        d -= d * t; x1 = (float)W;
    }
    float x0floor = floorf(x0);
    int x0i = (int)x0floor;
    float x1ceil = ceilf(x1);
    int x1i = (int)x1ceil;
    if (x0i < *tmin) *tmin = x0i;
    if (x1i > *tmax) *tmax = x1i;
    if (x1i <= x0i + 1) {
        float xmf = 0.5f * (x0 + x1) - x0floor;
        a[x0i] += d - d * xmf;
        a[x0i + 1] += d * xmf;
        if (x0i + 1 > *tmax) *tmax = x0i + 1;
    } else {
        float s = 1.0f / (x1 - x0);
        float x0f = x0 - x0floor;
        float a0 = 0.5f * s * (1.0f - x0f) * (1.0f - x0f);
        float x1f = x1 - x1ceil + 1.0f;
        float am = 0.5f * s * x1f * x1f;
        a[x0i] += d * a0;
        if (x1i == x0i + 2) {
            a[x0i + 1] += d * (1.0f - a0 - am);
        } else {
            float a1 = s * (1.5f - x0f);
            a[x0i + 1] += d * (a1 - a0);
            for (int xi = x0i + 2; xi < x1i - 1; xi++) a[xi] += d * s;
            float a2 = a1 + (float)(x1i - x0i - 3) * s;
            a[x1i - 1] += d * (1.0f - a2 - am);
        }
        a[x1i] += d * am;
    }
}

/* reusable scratch (grown on demand, never shrunk) */
typedef struct { void *p; size_t cap; } Scratch;
static _Thread_local Scratch sc_edges, sc_head, sc_acc, sc_cov, sc_active;
static void *scratch_get(Scratch *s, size_t n, bool zero) {
    if (n > s->cap) { free(s->p); s->cap = n + n / 2 + 64; s->p = zero ? calloc(1, s->cap) : malloc(s->cap); if (!s->p) s->cap = 0; }
    return s->p;
}

#define GAP_MIN 24 /* zero gap (pixels) that splits a row into separate spans */

void raster_fill(const PolyList *pl, int rule, IRect clip, bool unbounded, RowFn fn, void *ud) {
    if (irect_empty(clip)) return;
    int W = clip.x1 - clip.x0, H = clip.y1 - clip.y0;

    /* ---- count edges for exact allocation ---- */
    int maxe = 0;
    for (int s = 0; s < pl->nsub; s++) { int n = poly_sub_end(pl, s) - pl->start[s]; if (n >= 2) maxe += n; }
    if (maxe == 0 && !unbounded) return;

    Edge *edges = scratch_get(&sc_edges, sizeof(Edge) * (size_t)(maxe ? maxe : 1), false);
    int *head = scratch_get(&sc_head, sizeof(int) * (size_t)(H + 1), false);
    if (!edges || !head) return;
    int ne = 0;
    for (int i = 0; i <= H; i++) head[i] = -1;
    int row_min = H, row_max = -1;
    const float ox = (float)clip.x0, oy = (float)clip.y0;

    for (int s = 0; s < pl->nsub; s++) {
        int a = pl->start[s], b = poly_sub_end(pl, s);
        if (b - a < 2) continue;
        for (int i = a; i < b; i++) {
            int j = (i + 1 < b) ? i + 1 : a;
            double ax = pl->xy[i * 2], ay = pl->xy[i * 2 + 1], bx = pl->xy[j * 2], by = pl->xy[j * 2 + 1];
            if (!(isfinite(ax) && isfinite(ay) && isfinite(bx) && isfinite(by))) continue;
            float dir = 1;
            if (ay > by) { double t; t = ax; ax = bx; bx = t; t = ay; ay = by; by = t; dir = -1; }
            if (ay == by) continue;
            double dxdy = (bx - ax) / (by - ay);
            double y0 = ay - oy, y1 = by - oy, x0 = ax - ox;
            if (y1 <= 0 || y0 >= H) continue;
            if (y0 < 0) { x0 += dxdy * (0 - y0); y0 = 0; }
            if (y1 > H) y1 = H;
            if (y1 <= y0) continue;
            if (x0 > 1e7) x0 = 1e7; else if (x0 < -1e7) x0 = -1e7;
            Edge *e = &edges[ne];
            e->y0 = (float)y0; e->y1 = (float)y1; e->x0 = (float)x0; e->dxdy = (float)dxdy; e->dir = dir;
            int row = (int)floor(y0);
            if (row >= H) row = H - 1;
            e->next = head[row]; head[row] = ne; ne++;
            if (row < row_min) row_min = row;
            int lastrow = (int)ceil(y1) - 1;
            if (lastrow > row_max) row_max = lastrow;
        }
    }
    if (ne == 0 && !unbounded) return;

    /* acc and cov must be all-zero on entry: kept that way by clearing exactly what we touch */
    float *acc = scratch_get(&sc_acc, ((size_t)W + 4) * sizeof(float), true);
    uint8_t *cov = scratch_get(&sc_cov, (size_t)W + 4, true);
    int *active = scratch_get(&sc_active, sizeof(int) * (size_t)(ne ? ne : 1), false);
    if (!acc || !cov || !active) return;
    int nact = 0;

    int ystart = unbounded ? 0 : row_min, yend = unbounded ? H - 1 : row_max;
    for (int y = ystart; y <= yend; y++) {
        if (y >= 0 && y < H) for (int e = head[y]; e >= 0; e = edges[e].next) active[nact++] = e;
        if (nact == 0 && !unbounded) {
            int ny = y + 1; while (ny <= yend && head[ny] < 0) ny++;
            y = ny - 1; continue;
        }
        int tmin = W + 2, tmax = -1;
        float fy = (float)y;
        int k = 0;
        for (int i = 0; i < nact; i++) {
            Edge *e = &edges[active[i]];
            float ya = e->y0 > fy ? e->y0 : fy;
            float yb = e->y1 < fy + 1.0f ? e->y1 : fy + 1.0f;
            if (yb > ya) {
                float xa = e->x0 + (ya - e->y0) * e->dxdy;
                float xb = e->x0 + (yb - e->y0) * e->dxdy;
                acc_seg(acc, W, xa, xb, (yb - ya) * e->dir, &tmin, &tmax);
            }
            if (e->y1 > fy + 1.0f) active[k++] = active[i];
        }
        nact = k;

        if (tmax < 0) {
            if (unbounded) fn(ud, clip.y0 + y, clip.x0, clip.x1, cov);
            continue;
        }
        if (tmin < 0) tmin = 0;
        if (tmax > W) tmax = W;

        /* prefix-sum the accumulation row into coverage, skipping constant runs, and emit non-empty spans */
        float sum = 0; uint8_t last = 0;
        int x = tmin, run0 = -1, zend = tmin;   /* zend: end of cov range that may be non-zero */
        const int xlim = tmax < W - 1 ? tmax : W - 1;
        while (x <= xlim) {
            float v = acc[x];
            if (v != 0.0f) {
                sum += v; acc[x] = 0;
                float c = sum < 0 ? -sum : sum;
                if (rule == FILL_EVENODD) { c = fmodf(c, 2.0f); if (c > 1.0f) c = 2.0f - c; }
                else if (c > 1.0f) c = 1.0f;
                last = (uint8_t)(c * 255.0f + 0.5f);
                cov[x] = last;
                if (run0 < 0) run0 = x;
                zend = x + 1; x++;
                continue;
            }
            int e = x + 1;
            while (e <= xlim && acc[e] == 0.0f) e++;
            if (last) { memset(cov + x, last, (size_t)(e - x)); if (run0 < 0) run0 = x; zend = e; }
            else if (run0 >= 0 && e - x >= GAP_MIN && !unbounded) {
                fn(ud, clip.y0 + y, clip.x0 + run0, clip.x0 + zend, cov + run0);
                memset(cov + run0, 0, (size_t)(zend - run0));
                run0 = -1;
            } else if (run0 >= 0) zend = e; /* short zero gap stays inside the span */
            x = e;
        }
        if (tmax <= W) acc[tmax] = 0;
        if (tmax + 1 <= W + 1) acc[tmax + 1] = 0;
        /* clipped on the right: coverage persists to the clip edge */
        if (xlim < W - 1 && last != 0 && tmax < W && fabsf(sum) > 0.01f) {
            memset(cov + xlim + 1, last, (size_t)(W - 1 - xlim));
            if (run0 < 0) run0 = xlim + 1;
            zend = W;
        }
        if (unbounded) {
            fn(ud, clip.y0 + y, clip.x0, clip.x1, cov);
            if (run0 >= 0) memset(cov + run0, 0, (size_t)(zend - run0));
        } else if (run0 >= 0) {
            fn(ud, clip.y0 + y, clip.x0 + run0, clip.x0 + zend, cov + run0);
            memset(cov + run0, 0, (size_t)(zend - run0));
        }
    }
}

/* ================================================================== */
/* A8 mask sink, blur                                                   */
/* ================================================================== */

void masksink_row(void *ud, int y, int x0, int x1, const uint8_t *cov) {
    MaskSink *m = ud;
    if (y < m->r.y0 || y >= m->r.y1) return;
    int w = m->r.x1 - m->r.x0;
    if (x0 < m->r.x0) { cov += m->r.x0 - x0; x0 = m->r.x0; }
    if (x1 > m->r.x1) x1 = m->r.x1;
    if (x1 <= x0) return;
    memcpy(m->a + (size_t)(y - m->r.y0) * w + (x0 - m->r.x0), cov, (size_t)(x1 - x0));
}

static void box_blur_h(const uint8_t *src, uint8_t *dst, int w, int h, int r) {
    if (r < 1) { memcpy(dst, src, (size_t)w * h); return; }
    float iarr = 1.0f / (r + r + 1);
    for (int y = 0; y < h; y++) {
        const uint8_t *s = src + (size_t)y * w; uint8_t *d = dst + (size_t)y * w;
        int sum = 0;
        /* edge handling: transparent outside */
        for (int i = 0; i <= r && i < w; i++) sum += s[i];
        for (int x = 0; x < w; x++) {
            d[x] = (uint8_t)(sum * iarr + 0.5f);
            int add = x + r + 1, sub = x - r;
            if (add < w) sum += s[add];
            if (sub >= 0) sum -= s[sub];
        }
    }
}
static void transpose(const uint8_t *s, uint8_t *d, int w, int h) {
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) d[(size_t)x * h + y] = s[(size_t)y * w + x];
}

void blur_a8(uint8_t *a, int w, int h, double sigma) {
    if (sigma < 0.3 || w <= 0 || h <= 0) return;
    const int n = 3;
    double wi = sqrt(12.0 * sigma * sigma / n + 1);
    int wl = (int)floor(wi); if (wl % 2 == 0) wl--;
    int wu = wl + 2;
    double mi = (12.0 * sigma * sigma - n * wl * wl - 4.0 * n * wl - 3.0 * n) / (-4.0 * wl - 4.0);
    int m = (int)lround(mi);
    uint8_t *tmp = malloc((size_t)w * h);
    if (!tmp) return;
    for (int i = 0; i < n; i++) {
        int r = ((i < m ? wl : wu) - 1) / 2;
        box_blur_h(a, tmp, w, h, r);
        transpose(tmp, a, w, h);              /* a is now h x w (transposed) */
        box_blur_h(a, tmp, h, w, r);
        transpose(tmp, a, h, w);              /* back */
    }
    free(tmp);
}
