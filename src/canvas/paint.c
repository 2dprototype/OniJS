#include "oni_canvas.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <strings.h>
#include <ctype.h>

#define PI_D 3.14159265358979323846

/* ================================================================== */
/* CSS colors                                                           */
/* ================================================================== */

static const struct { const char *n; uint32_t v; } NAMED[] = {
{"aliceblue",0xF0F8FF},{"antiquewhite",0xFAEBD7},{"aqua",0x00FFFF},{"aquamarine",0x7FFFD4},{"azure",0xF0FFFF},
{"beige",0xF5F5DC},{"bisque",0xFFE4C4},{"black",0x000000},{"blanchedalmond",0xFFEBCD},{"blue",0x0000FF},
{"blueviolet",0x8A2BE2},{"brown",0xA52A2A},{"burlywood",0xDEB887},{"cadetblue",0x5F9EA0},{"chartreuse",0x7FFF00},
{"chocolate",0xD2691E},{"coral",0xFF7F50},{"cornflowerblue",0x6495ED},{"cornsilk",0xFFF8DC},{"crimson",0xDC143C},
{"cyan",0x00FFFF},{"darkblue",0x00008B},{"darkcyan",0x008B8B},{"darkgoldenrod",0xB8860B},{"darkgray",0xA9A9A9},
{"darkgreen",0x006400},{"darkgrey",0xA9A9A9},{"darkkhaki",0xBDB76B},{"darkmagenta",0x8B008B},{"darkolivegreen",0x556B2F},
{"darkorange",0xFF8C00},{"darkorchid",0x9932CC},{"darkred",0x8B0000},{"darksalmon",0xE9967A},{"darkseagreen",0x8FBC8F},
{"darkslateblue",0x483D8B},{"darkslategray",0x2F4F4F},{"darkslategrey",0x2F4F4F},{"darkturquoise",0x00CED1},
{"darkviolet",0x9400D3},{"deeppink",0xFF1493},{"deepskyblue",0x00BFFF},{"dimgray",0x696969},{"dimgrey",0x696969},
{"dodgerblue",0x1E90FF},{"firebrick",0xB22222},{"floralwhite",0xFFFAF0},{"forestgreen",0x228B22},{"fuchsia",0xFF00FF},
{"gainsboro",0xDCDCDC},{"ghostwhite",0xF8F8FF},{"gold",0xFFD700},{"goldenrod",0xDAA520},{"gray",0x808080},
{"green",0x008000},{"greenyellow",0xADFF2F},{"grey",0x808080},{"honeydew",0xF0FFF0},{"hotpink",0xFF69B4},
{"indianred",0xCD5C5C},{"indigo",0x4B0082},{"ivory",0xFFFFF0},{"khaki",0xF0E68C},{"lavender",0xE6E6FA},
{"lavenderblush",0xFFF0F5},{"lawngreen",0x7CFC00},{"lemonchiffon",0xFFFACD},{"lightblue",0xADD8E6},{"lightcoral",0xF08080},
{"lightcyan",0xE0FFFF},{"lightgoldenrodyellow",0xFAFAD2},{"lightgray",0xD3D3D3},{"lightgreen",0x90EE90},{"lightgrey",0xD3D3D3},
{"lightpink",0xFFB6C1},{"lightsalmon",0xFFA07A},{"lightseagreen",0x20B2AA},{"lightskyblue",0x87CEFA},{"lightslategray",0x778899},
{"lightslategrey",0x778899},{"lightsteelblue",0xB0C4DE},{"lightyellow",0xFFFFE0},{"lime",0x00FF00},{"limegreen",0x32CD32},
{"linen",0xFAF0E6},{"magenta",0xFF00FF},{"maroon",0x800000},{"mediumaquamarine",0x66CDAA},{"mediumblue",0x0000CD},
{"mediumorchid",0xBA55D3},{"mediumpurple",0x9370DB},{"mediumseagreen",0x3CB371},{"mediumslateblue",0x7B68EE},
{"mediumspringgreen",0x00FA9A},{"mediumturquoise",0x48D1CC},{"mediumvioletred",0xC71585},{"midnightblue",0x191970},
{"mintcream",0xF5FFFA},{"mistyrose",0xFFE4E1},{"moccasin",0xFFE4B5},{"navajowhite",0xFFDEAD},{"navy",0x000080},
{"oldlace",0xFDF5E6},{"olive",0x808000},{"olivedrab",0x6B8E23},{"orange",0xFFA500},{"orangered",0xFF4500},
{"orchid",0xDA70D6},{"palegoldenrod",0xEEE8AA},{"palegreen",0x98FB98},{"paleturquoise",0xAFEEEE},{"palevioletred",0xDB7093},
{"papayawhip",0xFFEFD5},{"peachpuff",0xFFDAB9},{"peru",0xCD853F},{"pink",0xFFC0CB},{"plum",0xDDA0DD},
{"powderblue",0xB0E0E6},{"purple",0x800080},{"rebeccapurple",0x663399},{"red",0xFF0000},{"rosybrown",0xBC8F8F},
{"royalblue",0x4169E1},{"saddlebrown",0x8B4513},{"salmon",0xFA8072},{"sandybrown",0xF4A460},{"seagreen",0x2E8B57},
{"seashell",0xFFF5EE},{"sienna",0xA0522D},{"silver",0xC0C0C0},{"skyblue",0x87CEEB},{"slateblue",0x6A5ACD},
{"slategray",0x708090},{"slategrey",0x708090},{"snow",0xFFFAFA},{"springgreen",0x00FF7F},{"steelblue",0x4682B4},
{"tan",0xD2B48C},{"teal",0x008080},{"thistle",0xD8BFD8},{"tomato",0xFF6347},{"turquoise",0x40E0D0},
{"violet",0xEE82EE},{"wheat",0xF5DEB3},{"white",0xFFFFFF},{"whitesmoke",0xF5F5F5},{"yellow",0xFFFF00},
{"yellowgreen",0x9ACD32},
};

static int hexv(int c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}
static float q8(float v) { /* quantise to 8-bit like browsers */
    if (v < 0) v = 0; if (v > 1) v = 1;
    return floorf(v * 255.0f + 0.5f) / 255.0f;
}

static const char *skipws(const char *s) { while (*s && isspace((unsigned char)*s)) s++; return s; }

/* parse number with optional % ; returns false on error */
static bool parse_num(const char **ps, double *v, bool *pct) {
    const char *s = skipws(*ps);
    char *end;
    double d = strtod(s, &end);
    if (end == s) return false;
    *pct = false;
    if (*end == '%') { *pct = true; end++; }
    *v = d; *ps = end;
    return true;
}

static float hue2rgb(float p, float q, float t) {
    if (t < 0) t += 1; if (t > 1) t -= 1;
    if (t < 1.0f / 6) return p + (q - p) * 6 * t;
    if (t < 0.5f) return q;
    if (t < 2.0f / 3) return p + (q - p) * (2.0f / 3 - t) * 6;
    return p;
}

bool css_parse_color(const char *str, ColorF *out) {
    const char *s = skipws(str);
    size_t len = strlen(s);
    while (len && isspace((unsigned char)s[len - 1])) len--;
    if (len == 0) return false;
    char buf[64];
    if (s[0] == '#') {
        const char *h = s + 1; size_t n = len - 1;
        int v[8];
        if (n != 3 && n != 4 && n != 6 && n != 8) return false;
        for (size_t i = 0; i < n; i++) { v[i] = hexv(h[i]); if (v[i] < 0) return false; }
        float r, g, b, a = 1;
        if (n <= 4) { r = (v[0] * 17) / 255.0f; g = (v[1] * 17) / 255.0f; b = (v[2] * 17) / 255.0f; if (n == 4) a = (v[3] * 17) / 255.0f; }
        else { r = (v[0] * 16 + v[1]) / 255.0f; g = (v[2] * 16 + v[3]) / 255.0f; b = (v[4] * 16 + v[5]) / 255.0f; if (n == 8) a = (v[6] * 16 + v[7]) / 255.0f; }
        out->r = r; out->g = g; out->b = b; out->a = a;
        return true;
    }
    if (len >= sizeof buf) return false;
    memcpy(buf, s, len); buf[len] = 0;
    for (size_t i = 0; i < len; i++) buf[i] = (char)tolower((unsigned char)buf[i]);

    if (!strcmp(buf, "transparent")) { out->r = out->g = out->b = out->a = 0; return true; }
    bool isrgb = !strncmp(buf, "rgb(", 4) || !strncmp(buf, "rgba(", 5);
    bool ishsl = !strncmp(buf, "hsl(", 4) || !strncmp(buf, "hsla(", 5);
    if (isrgb || ishsl) {
        const char *p = strchr(buf, '(') + 1;
        double c[3]; bool pc[3]; double a = 1; bool apct = false;
        for (int i = 0; i < 3; i++) {
            if (!parse_num(&p, &c[i], &pc[i])) return false;
            if (ishsl && i == 0) { /* optional deg unit */ if (!strncmp(p, "deg", 3)) p += 3; }
            p = skipws(p);
            if (*p == ',') p++;
        }
        p = skipws(p);
        if (*p == '/' || (*p && *p != ')')) { if (*p == '/') p++; if (!parse_num(&p, &a, &apct)) return false; if (apct) a /= 100.0; p = skipws(p); }
        if (*p != ')') return false;
        if (a < 0) a = 0; if (a > 1) a = 1;
        if (isrgb) {
            double rgb[3];
            for (int i = 0; i < 3; i++) rgb[i] = pc[i] ? c[i] * 255.0 / 100.0 : c[i];
            out->r = q8((float)(rgb[0] / 255.0)); out->g = q8((float)(rgb[1] / 255.0)); out->b = q8((float)(rgb[2] / 255.0));
        } else {
            float h = (float)fmod(c[0], 360.0); if (h < 0) h += 360; h /= 360.0f;
            float sat = (float)(c[1] / 100.0), l = (float)(c[2] / 100.0);
            if (sat < 0) sat = 0; if (sat > 1) sat = 1; if (l < 0) l = 0; if (l > 1) l = 1;
            float r, g, b;
            if (sat == 0) r = g = b = l;
            else {
                float q = l < 0.5f ? l * (1 + sat) : l + sat - l * sat, pp = 2 * l - q;
                r = hue2rgb(pp, q, h + 1.0f / 3); g = hue2rgb(pp, q, h); b = hue2rgb(pp, q, h - 1.0f / 3);
            }
            out->r = q8(r); out->g = q8(g); out->b = q8(b);
        }
        out->a = (float)a;
        return true;
    }
    int lo = 0, hi = (int)(sizeof NAMED / sizeof NAMED[0]) - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2, c = strcmp(buf, NAMED[mid].n);
        if (c == 0) {
            uint32_t v = NAMED[mid].v;
            out->r = ((v >> 16) & 255) / 255.0f; out->g = ((v >> 8) & 255) / 255.0f; out->b = (v & 255) / 255.0f; out->a = 1;
            return true;
        }
        if (c < 0) hi = mid - 1; else lo = mid + 1;
    }
    return false;
}

void css_color_to_string(ColorF c, char *buf, size_t n) {
    int r = (int)lroundf(c.r * 255), g = (int)lroundf(c.g * 255), b = (int)lroundf(c.b * 255);
    int a8 = (int)lroundf(c.a * 255);
    if (a8 >= 255) { snprintf(buf, n, "#%02x%02x%02x", r, g, b); return; }
    char ab[32];
    float af = a8 / 255.0f;
    snprintf(ab, sizeof ab, "%.2f", af);
    if (fabsf(roundf(af * 100) / 100 * 255 - a8) > 0.5f) snprintf(ab, sizeof ab, "%.3f", af);
    /* trim trailing zeros */
    char *dot = strchr(ab, '.');
    if (dot) { char *e = ab + strlen(ab) - 1; while (e > dot && *e == '0') *e-- = 0; if (e == dot) *e = 0; }
    snprintf(buf, n, "rgba(%d, %d, %d, %s)", r, g, b, ab);
}

/* ================================================================== */
/* Packed pixel helpers                                                 */
/* ================================================================== */

static inline uint32_t mul_px(uint32_t p, uint32_t a) { /* p * a/255, a in 0..255 */
    uint32_t rb = (p & 0x00FF00FFu) * a + 0x00800080u;
    rb = ((rb + ((rb >> 8) & 0x00FF00FFu)) >> 8) & 0x00FF00FFu;
    uint32_t ag = ((p >> 8) & 0x00FF00FFu) * a + 0x00800080u;
    ag = (ag + ((ag >> 8) & 0x00FF00FFu)) & 0xFF00FF00u;
    return rb | ag;
}
static inline uint32_t add_sat(uint32_t a, uint32_t b) {
    uint32_t rb = (a & 0x00FF00FFu) + (b & 0x00FF00FFu);
    uint32_t ag = ((a >> 8) & 0x00FF00FFu) + ((b >> 8) & 0x00FF00FFu);
    rb |= ((rb >> 8) & 0x00010001u) * 0xFF;
    ag |= ((ag >> 8) & 0x00010001u) * 0xFF;
    return (rb & 0x00FF00FFu) | ((ag & 0x00FF00FFu) << 8);
}
static inline uint32_t lerp_px(uint32_t a, uint32_t b, uint32_t t) { /* t in 0..256 */
    uint32_t it = 256 - t;
    uint32_t rb = (a & 0x00FF00FFu) * it + (b & 0x00FF00FFu) * t;
    uint32_t ag = ((a >> 8) & 0x00FF00FFu) * it + ((b >> 8) & 0x00FF00FFu) * t;
    return ((rb >> 8) & 0x00FF00FFu) | (ag & 0xFF00FF00u);
}
static inline uint32_t mul255(uint32_t a, uint32_t b) { uint32_t t = a * b + 128; return (t + (t >> 8)) >> 8; }

uint32_t color_premul_u32(ColorF c) {
    float a = c.a < 0 ? 0 : (c.a > 1 ? 1 : c.a);
    uint32_t A = (uint32_t)lroundf(a * 255);
    uint32_t R = (uint32_t)lroundf(fminf(fmaxf(c.r, 0), 1) * a * 255), G = (uint32_t)lroundf(fminf(fmaxf(c.g, 0), 1) * a * 255),
             B = (uint32_t)lroundf(fminf(fmaxf(c.b, 0), 1) * a * 255);
    return R | (G << 8) | (B << 16) | (A << 24);
}

/* ================================================================== */
/* Gradients                                                            */
/* ================================================================== */

Gradient *gradient_new(GradKind k, const double *v) {
    Gradient *g = calloc(1, sizeof *g);
    g->refs = 1; g->kind = k;
    int n = k == GRAD_LINEAR ? 4 : k == GRAD_RADIAL ? 6 : 3;
    for (int i = 0; i < n; i++) g->v[i] = v[i];
    return g;
}
void gradient_retain(Gradient *g) { if (g) g->refs++; }
void gradient_release(Gradient *g) {
    if (!g || --g->refs > 0) return;
    free(g->stops); free(g->lut); free(g);
}
void gradient_add_stop(Gradient *g, float off, ColorF c) {
    if (g->nstops >= g->stopcap) { g->stopcap = g->stopcap ? g->stopcap * 2 : 8; g->stops = realloc(g->stops, g->stopcap * sizeof(GradStop)); }
    /* stable insertion keeping offsets sorted */
    int i = g->nstops;
    while (i > 0 && g->stops[i - 1].off > off) { g->stops[i] = g->stops[i - 1]; i--; }
    g->stops[i].off = off; g->stops[i].c = c;
    g->nstops++;
    free(g->lut); g->lut = NULL;
}

static void grad_build_lut(Gradient *g) {
    g->lut = malloc(GRAD_LUT_N * sizeof(uint32_t));
    if (g->nstops == 0) { memset(g->lut, 0, GRAD_LUT_N * 4); return; }
    int si = 0;
    for (int i = 0; i < GRAD_LUT_N; i++) {
        float t = (float)i / (GRAD_LUT_N - 1);
        ColorF c;
        if (t <= g->stops[0].off) c = g->stops[0].c;
        else if (t >= g->stops[g->nstops - 1].off) c = g->stops[g->nstops - 1].c;
        else {
            while (si + 1 < g->nstops && g->stops[si + 1].off < t) si++;
            while (si > 0 && g->stops[si].off > t) si--;
            GradStop *a = &g->stops[si], *b = &g->stops[si + 1];
            float span = b->off - a->off, f = span > 0 ? (t - a->off) / span : 1.0f;
            c.r = a->c.r + (b->c.r - a->c.r) * f; c.g = a->c.g + (b->c.g - a->c.g) * f;
            c.b = a->c.b + (b->c.b - a->c.b) * f; c.a = a->c.a + (b->c.a - a->c.a) * f;
        }
        g->lut[i] = color_premul_u32(c);
    }
}

/* ================================================================== */
/* Shaders                                                              */
/* ================================================================== */

static inline int wrap_i(int v, int n) { v %= n; return v < 0 ? v + n : v; }

static void shade_gradient(const Paint *p, int y, int x0, int x1, uint32_t *out) {
    Gradient *g = p->grad;
    if (!g->lut) grad_build_lut(g);
    const uint32_t *lut = g->lut;
    const Mat *m = &p->inv;
    double Y = y + 0.5;
    int n = x1 - x0;
    if (g->kind == GRAD_LINEAR) {
        double dx = g->v[2] - g->v[0], dy = g->v[3] - g->v[1], l2 = dx * dx + dy * dy;
        if (l2 == 0) { memset(out, 0, (size_t)n * 4); return; }
        double tx = (m->a * dx + m->b * dy) / l2, ty = (m->c * dx + m->d * dy) / l2;
        double t0 = ((m->e - g->v[0]) * dx + (m->f - g->v[1]) * dy) / l2 + tx * (x0 + 0.5) + ty * Y;
        for (int i = 0; i < n; i++) {
            double t = t0 + tx * i;
            int idx = t <= 0 ? 0 : (t >= 1 ? GRAD_LUT_N - 1 : (int)(t * (GRAD_LUT_N - 1) + 0.5));
            out[i] = lut[idx];
        }
    } else if (g->kind == GRAD_RADIAL) {
        double cx0 = g->v[0], cy0 = g->v[1], r0 = g->v[2], cx1 = g->v[3], cy1 = g->v[4], r1 = g->v[5];
        double cdx = cx1 - cx0, cdy = cy1 - cy0, dr = r1 - r0;
        double a = cdx * cdx + cdy * cdy - dr * dr;
        for (int i = 0; i < n; i++) {
            double X = x0 + i + 0.5;
            double ux = m->a * X + m->c * Y + m->e - cx0, uy = m->b * X + m->d * Y + m->f - cy0;
            double b = ux * cdx + uy * cdy + r0 * dr;
            double c = ux * ux + uy * uy - r0 * r0;
            double t; bool ok = false;
            if (fabs(a) < 1e-12) {
                if (fabs(b) > 1e-12) { t = c / (2 * b); ok = (r0 + t * dr >= 0); } else t = 0;
                if (!ok) t = 0;
            } else {
                double disc = b * b - a * c;
                if (disc >= 0) {
                    double sq = sqrt(disc);
                    double t1 = (b + sq) / a, t2 = (b - sq) / a;
                    if (t1 < t2) { double tmp = t1; t1 = t2; t2 = tmp; }
                    if (r0 + t1 * dr >= 0) { t = t1; ok = true; }
                    else if (r0 + t2 * dr >= 0) { t = t2; ok = true; }
                    else t = 0;
                } else t = 0;
            }
            if (!ok) { out[i] = 0; continue; }
            int idx = t <= 0 ? 0 : (t >= 1 ? GRAD_LUT_N - 1 : (int)(t * (GRAD_LUT_N - 1) + 0.5));
            out[i] = lut[idx];
        }
    } else { /* conic */
        double cx = g->v[0], cy = g->v[1], ang = g->v[2];
        for (int i = 0; i < n; i++) {
            double X = x0 + i + 0.5;
            double ux = m->a * X + m->c * Y + m->e - cx, uy = m->b * X + m->d * Y + m->f - cy;
            double t = (atan2(uy, ux) - ang) / (2 * PI_D);
            t -= floor(t);
            int idx = (int)(t * (GRAD_LUT_N - 1) + 0.5);
            out[i] = lut[idx];
        }
    }
}

static inline bool img_fetch(const Paint *p, int ix, int iy, uint32_t *px) {
    const Pixmap *im = p->img;
    if (p->is_pattern) {
        if (ix < 0 || ix >= im->w) { if (p->repeat == REPEAT_XY || p->repeat == REPEAT_X) ix = wrap_i(ix, im->w); else return false; }
        if (iy < 0 || iy >= im->h) { if (p->repeat == REPEAT_XY || p->repeat == REPEAT_Y) iy = wrap_i(iy, im->h); else return false; }
    } else { /* clamp to source rect */
        if (ix < p->src.x0) ix = p->src.x0; else if (ix >= p->src.x1) ix = p->src.x1 - 1;
        if (iy < p->src.y0) iy = p->src.y0; else if (iy >= p->src.y1) iy = p->src.y1 - 1;
    }
    *px = im->px[(size_t)iy * im->w + ix];
    return true;
}

static inline void cubic_weights(double t, double w[4]) {
    double t2 = t * t, t3 = t2 * t;
    w[0] = -0.5 * t + t2 - 0.5 * t3;
    w[1] = 1.0 - 2.5 * t2 + 1.5 * t3;
    w[2] = 0.5 * t + 2.0 * t2 - 1.5 * t3;
    w[3] = -0.5 * t2 + 0.5 * t3;
}

static uint32_t sample_bicubic(const Paint *p, double u, double v, int bx0, int by0, int bx1, int by1) {
    double uf = u - 0.5, vf = v - 0.5;
    int ix = (int)floor(uf), iy = (int)floor(vf);
    double wx[4], wy[4];
    cubic_weights(uf - ix, wx);
    cubic_weights(vf - iy, wy);
    double r = 0, g = 0, b = 0, a = 0;
    const uint32_t *base = p->img->px;
    int stride = p->img->w;
    bool inside = (ix - 1 >= bx0 && ix + 2 < bx1 && iy - 1 >= by0 && iy + 2 < by1);
    for (int j = 0; j < 4; j++) {
        double yw = wy[j];
        int sj = iy - 1 + j;
        for (int i = 0; i < 4; i++) {
            uint32_t px = 0;
            int si = ix - 1 + i;
            if (inside) px = base[(size_t)sj * stride + si];
            else img_fetch(p, si, sj, &px);
            double w = wx[i] * yw;
            r += (px & 255) * w;
            g += ((px >> 8) & 255) * w;
            b += ((px >> 16) & 255) * w;
            a += ((px >> 24) & 255) * w;
        }
    }
    int ia = (int)lround(a); if (ia < 0) ia = 0; else if (ia > 255) ia = 255;
    int ir = (int)lround(r); if (ir < 0) ir = 0; else if (ir > ia) ir = ia;
    int ig = (int)lround(g); if (ig < 0) ig = 0; else if (ig > ia) ig = ia;
    int ib = (int)lround(b); if (ib < 0) ib = 0; else if (ib > ia) ib = ia;
    return (uint32_t)ir | ((uint32_t)ig << 8) | ((uint32_t)ib << 16) | ((uint32_t)ia << 24);
}

static void shade_image(const Paint *p, int y, int x0, int x1, uint32_t *out) {
    const Mat *m = &p->inv;
    int n = x1 - x0;
    const Pixmap *im = p->img;
    if (im->w == 0 || im->h == 0) { memset(out, 0, (size_t)n * 4); return; }
    /* fast path: pure integer translation */
    if (m->a == 1 && m->d == 1 && m->b == 0 && m->c == 0 && m->e == floor(m->e) && m->f == floor(m->f) && !p->is_pattern) {
        int iy = y + (int)m->f;
        if (iy < p->src.y0) iy = p->src.y0; else if (iy >= p->src.y1) iy = p->src.y1 - 1;
        const uint32_t *row = im->px + (size_t)iy * im->w;
        int ox = (int)m->e;
        for (int i = 0; i < n; i++) {
            int ix = x0 + i + ox;
            if (ix < p->src.x0) ix = p->src.x0; else if (ix >= p->src.x1) ix = p->src.x1 - 1;
            out[i] = row[ix];
        }
        return;
    }
    double Y = y + 0.5;
    double u = m->a * (x0 + 0.5) + m->c * Y + m->e, v = m->b * (x0 + 0.5) + m->d * Y + m->f;
    /* region in which every sample can be addressed directly, without clamping/wrapping */
    const int bx0 = p->is_pattern ? 0 : p->src.x0, by0 = p->is_pattern ? 0 : p->src.y0;
    const int bx1 = p->is_pattern ? im->w : p->src.x1, by1 = p->is_pattern ? im->h : p->src.y1;
    const uint32_t *base = im->px; const int stride = im->w;
    const double du = m->a, dv = m->b;
    if (!p->smooth) {
        for (int i = 0; i < n; i++, u += du, v += dv) {
            int ix = (int)u; if (u < ix) ix--;
            int iy = (int)v; if (v < iy) iy--;
            if (ix >= bx0 && ix < bx1 && iy >= by0 && iy < by1) { out[i] = base[(size_t)iy * stride + ix]; continue; }
            uint32_t px;
            out[i] = img_fetch(p, ix, iy, &px) ? px : 0;
        }
    } else if (p->smooth_quality >= 2) {
        for (int i = 0; i < n; i++, u += du, v += dv)
            out[i] = sample_bicubic(p, u, v, bx0, by0, bx1, by1);
    } else if (fabs(u) < 16000 && fabs(v) < 16000 && fabs(u + du * n) < 16000 && fabs(v + dv * n) < 16000) {
        /* 16.16 fixed point bilinear */
        int64_t fu = (int64_t)floor((u - 0.5) * 65536.0 + 0.5), fv = (int64_t)floor((v - 0.5) * 65536.0 + 0.5);
        const int64_t fdu = (int64_t)llround(du * 65536.0), fdv = (int64_t)llround(dv * 65536.0);
        for (int i = 0; i < n; i++, fu += fdu, fv += fdv) {
            int ix = (int)(fu >> 16), iy = (int)(fv >> 16);
            uint32_t tx = (uint32_t)((fu & 0xFFFF) + 128) >> 8, ty = (uint32_t)((fv & 0xFFFF) + 128) >> 8; /* 0..256 */
            uint32_t p00, p10, p01, p11;
            if (ix >= bx0 && ix + 1 < bx1 && iy >= by0 && iy + 1 < by1) {
                const uint32_t *r0 = base + (size_t)iy * stride + ix, *r1 = r0 + stride;
                p00 = r0[0]; p10 = r0[1]; p01 = r1[0]; p11 = r1[1];
            } else {
                p00 = p10 = p01 = p11 = 0;
                img_fetch(p, ix, iy, &p00); img_fetch(p, ix + 1, iy, &p10);
                img_fetch(p, ix, iy + 1, &p01); img_fetch(p, ix + 1, iy + 1, &p11);
            }
            out[i] = lerp_px(lerp_px(p00, p10, tx), lerp_px(p01, p11, tx), ty);
        }
    } else {
        for (int i = 0; i < n; i++, u += du, v += dv) {
            double uf = u - 0.5, vf = v - 0.5;
            int ix = (int)uf; if (uf < ix) ix--;
            int iy = (int)vf; if (vf < iy) iy--;
            uint32_t tx = (uint32_t)((uf - ix) * 256.0 + 0.5), ty = (uint32_t)((vf - iy) * 256.0 + 0.5);
            uint32_t p00, p10, p01, p11;
            if (ix >= bx0 && ix + 1 < bx1 && iy >= by0 && iy + 1 < by1) {
                const uint32_t *r0 = base + (size_t)iy * stride + ix, *r1 = r0 + stride;
                p00 = r0[0]; p10 = r0[1]; p01 = r1[0]; p11 = r1[1];
            } else {
                p00 = p10 = p01 = p11 = 0;
                img_fetch(p, ix, iy, &p00); img_fetch(p, ix + 1, iy, &p10);
                img_fetch(p, ix, iy + 1, &p01); img_fetch(p, ix + 1, iy + 1, &p11);
            }
            out[i] = lerp_px(lerp_px(p00, p10, tx), lerp_px(p01, p11, tx), ty);
        }
    }
}

void paint_shade_row(const Paint *p, int y, int x0, int x1, uint32_t *out) {
    int n = x1 - x0;
    switch (p->kind) {
    case PAINT_SOLID: for (int i = 0; i < n; i++) out[i] = p->solid; break;
    case PAINT_GRADIENT: shade_gradient(p, y, x0, x1, out); break;
    case PAINT_IMAGE: shade_image(p, y, x0, x1, out); break;
    }
}

/* ================================================================== */
/* Compositing                                                          */
/* ================================================================== */

static const char *OP_NAMES[OP__COUNT] = {
    "source-over", "source-in", "source-out", "source-atop", "destination-over", "destination-in",
    "destination-out", "destination-atop", "lighter", "copy", "xor", "multiply", "screen", "overlay",
    "darken", "lighten", "color-dodge", "color-burn", "hard-light", "soft-light", "difference",
    "exclusion", "hue", "saturation", "color", "luminosity" };

const char *op_name(CompositeOp op) { return OP_NAMES[op]; }
bool op_from_name(const char *s, CompositeOp *out) {
    for (int i = 0; i < OP__COUNT; i++) if (!strcmp(s, OP_NAMES[i])) { *out = (CompositeOp)i; return true; }
    return false;
}
bool op_is_unbounded(CompositeOp op) {
    return op == OP_SOURCE_IN || op == OP_SOURCE_OUT || op == OP_DESTINATION_IN || op == OP_DESTINATION_ATOP || op == OP_COPY;
}

/* ---- blend functions (straight float colors) ---- */
static inline float b_hardlight(float cb, float cs) { return cs <= 0.5f ? cb * 2 * cs : cb + (2 * cs - 1) - cb * (2 * cs - 1); }
static float blend_ch(CompositeOp op, float cb, float cs) {
    switch (op) {
    case OP_MULTIPLY: return cb * cs;
    case OP_SCREEN: return cb + cs - cb * cs;
    case OP_OVERLAY: return b_hardlight(cs, cb);
    case OP_DARKEN: return cb < cs ? cb : cs;
    case OP_LIGHTEN: return cb > cs ? cb : cs;
    case OP_COLOR_DODGE: if (cb == 0) return 0; if (cs >= 1) return 1; { float v = cb / (1 - cs); return v > 1 ? 1 : v; }
    case OP_COLOR_BURN: if (cb >= 1) return 1; if (cs <= 0) return 0; { float v = (1 - cb) / cs; return 1 - (v > 1 ? 1 : v); }
    case OP_HARD_LIGHT: return b_hardlight(cb, cs);
    case OP_SOFT_LIGHT: {
        if (cs <= 0.5f) return cb - (1 - 2 * cs) * cb * (1 - cb);
        float d = cb <= 0.25f ? ((16 * cb - 12) * cb + 4) * cb : sqrtf(cb);
        return cb + (2 * cs - 1) * (d - cb);
    }
    case OP_DIFFERENCE: return fabsf(cb - cs);
    case OP_EXCLUSION: return cb + cs - 2 * cb * cs;
    default: return cs;
    }
}
static inline float lum(const float *c) { return 0.3f * c[0] + 0.59f * c[1] + 0.11f * c[2]; }
static void clip_color(float *c) {
    float l = lum(c), n = fminf(c[0], fminf(c[1], c[2])), x = fmaxf(c[0], fmaxf(c[1], c[2]));
    if (n < 0) for (int i = 0; i < 3; i++) c[i] = l + (c[i] - l) * l / (l - n);
    if (x > 1) for (int i = 0; i < 3; i++) c[i] = l + (c[i] - l) * (1 - l) / (x - l);
}
static void set_lum(const float *c, float l, float *out) {
    float d = l - lum(c);
    for (int i = 0; i < 3; i++) out[i] = c[i] + d;
    clip_color(out);
}
static inline float sat(const float *c) { return fmaxf(c[0], fmaxf(c[1], c[2])) - fminf(c[0], fminf(c[1], c[2])); }
static void set_sat(const float *c, float s, float *out) {
    int mx = 0, mn = 0;
    for (int i = 1; i < 3; i++) { if (c[i] > c[mx]) mx = i; if (c[i] < c[mn]) mn = i; }
    if (mx == mn) { out[0] = out[1] = out[2] = 0; return; }
    int md = 3 - mx - mn;
    out[md] = (c[md] - c[mn]) * s / (c[mx] - c[mn]);
    out[mx] = s; out[mn] = 0;
}
static void blend_nonsep(CompositeOp op, const float *cb, const float *cs, float *out) {
    float t[3];
    switch (op) {
    case OP_HUE: set_sat(cs, sat(cb), t); set_lum(t, lum(cb), out); break;
    case OP_SATURATION: set_sat(cb, sat(cs), t); set_lum(t, lum(cb), out); break;
    case OP_COLOR: set_lum(cs, lum(cb), out); break;
    default: set_lum(cb, lum(cs), out); break; /* luminosity */
    }
}

static uint32_t blend_px(CompositeOp op, uint32_t s, uint32_t d) {
    float sa = (s >> 24) / 255.0f, da = (d >> 24) / 255.0f;
    if (sa == 0) return d;
    float sc[3], dc[3], B[3];
    for (int i = 0; i < 3; i++) {
        sc[i] = ((s >> (8 * i)) & 255) / 255.0f / sa;
        dc[i] = da > 0 ? ((d >> (8 * i)) & 255) / 255.0f / da : 0;
        if (sc[i] > 1) sc[i] = 1; if (dc[i] > 1) dc[i] = 1;
    }
    if (op >= OP_HUE) blend_nonsep(op, dc, sc, B);
    else for (int i = 0; i < 3; i++) B[i] = blend_ch(op, dc[i], sc[i]);
    float oa = sa + da - sa * da;
    uint32_t r = 0;
    for (int i = 0; i < 3; i++) {
        float sp = ((s >> (8 * i)) & 255) / 255.0f, dp = ((d >> (8 * i)) & 255) / 255.0f;
        float v = sp * (1 - da) + dp * (1 - sa) + sa * da * B[i];
        int iv = (int)(v * 255.0f + 0.5f); if (iv > 255) iv = 255; if (iv < 0) iv = 0;
        r |= (uint32_t)iv << (8 * i);
    }
    int ia = (int)(oa * 255.0f + 0.5f); if (ia > 255) ia = 255;
    return r | ((uint32_t)ia << 24);
}

static inline uint32_t comp_px(CompositeOp op, uint32_t s, uint32_t d) {
    uint32_t sa = s >> 24, da = d >> 24, Fa, Fb;
    switch (op) {
    case OP_SOURCE_OVER: return add_sat(s, mul_px(d, 255 - sa));
    case OP_SOURCE_IN: Fa = da; Fb = 0; break;
    case OP_SOURCE_OUT: Fa = 255 - da; Fb = 0; break;
    case OP_SOURCE_ATOP: Fa = da; Fb = 255 - sa; break;
    case OP_DESTINATION_OVER: Fa = 255 - da; Fb = 255; break;
    case OP_DESTINATION_IN: Fa = 0; Fb = sa; break;
    case OP_DESTINATION_OUT: Fa = 0; Fb = 255 - sa; break;
    case OP_DESTINATION_ATOP: Fa = 255 - da; Fb = sa; break;
    case OP_LIGHTER: Fa = 255; Fb = 255; break;
    case OP_COPY: return s;
    case OP_XOR: Fa = 255 - da; Fb = 255 - sa; break;
    default: return blend_px(op, s, d);
    }
    return add_sat(mul_px(s, Fa), mul_px(d, Fb));
}

/* ================================================================== */
/* Clip masks / blit                                                    */
/* ================================================================== */

ClipMask *clipmask_retain(ClipMask *m) { if (m) m->refs++; return m; }
void clipmask_release(ClipMask *m) {
    if (!m || --m->refs > 0) return;
    free(m->a); free(m);
}

void blit_init(BlitCtx *b) { memset(b, 0, sizeof *b); }
void blit_free(BlitCtx *b) { free(b->srcbuf); free(b->covbuf); memset(b, 0, sizeof *b); }

void blit_row(void *ud, int y, int x0, int x1, const uint8_t *cov) {
    BlitCtx *b = ud;
    if (y < b->clip.y0 || y >= b->clip.y1) return;
    if (x0 < b->clip.x0) { cov += b->clip.x0 - x0; x0 = b->clip.x0; }
    if (x1 > b->clip.x1) x1 = b->clip.x1;
    int n = x1 - x0;
    if (n <= 0) return;
    if (n > b->bufcap) {
        b->bufcap = n + 256;
        b->srcbuf = realloc(b->srcbuf, (size_t)b->bufcap * 4);
        b->covbuf = realloc(b->covbuf, (size_t)b->bufcap);
        if (!b->srcbuf || !b->covbuf) { b->bufcap = 0; return; }
    }
    /* clip mask */
    if (b->mask) {
        const ClipMask *m = b->mask;
        if (y < m->r.y0 || y >= m->r.y1) return;
        int mw = m->r.x1 - m->r.x0;
        const uint8_t *mrow = m->a + (size_t)(y - m->r.y0) * mw;
        for (int i = 0; i < n; i++) {
            int mx = x0 + i - m->r.x0;
            uint32_t mv = (mx < 0 || mx >= mw) ? 0 : mrow[mx];
            b->covbuf[i] = (uint8_t)mul255(cov[i], mv);
        }
        cov = b->covbuf;
    }
    uint32_t *d = b->dst->px + (size_t)y * b->dst->w + x0;
    const Paint *p = &b->paint;
    uint32_t ga = b->alpha;

    if (p->kind == PAINT_SOLID) {
        uint32_t s = ga == 255 ? p->solid : mul_px(p->solid, ga);
        if (b->op == OP_SOURCE_OVER) {
            uint32_t sa = s >> 24;
            if (sa == 255) {
                for (int i = 0; i < n; i++) {
                    uint32_t c = cov[i];
                    if (c == 0) continue;
                    d[i] = c == 255 ? s : lerp_px(d[i], s, c + (c >> 7));
                }
            } else {
                for (int i = 0; i < n; i++) {
                    uint32_t c = cov[i];
                    if (c == 0) continue;
                    uint32_t sc = c == 255 ? s : mul_px(s, c);
                    d[i] = add_sat(sc, mul_px(d[i], 255 - (sc >> 24)));
                }
            }
        } else {
            for (int i = 0; i < n; i++) {
                uint32_t c = cov[i];
                uint32_t sc = c == 255 ? s : (c == 0 ? 0 : mul_px(s, c));
                if (c == 0 && !op_is_unbounded(b->op)) continue;
                d[i] = comp_px(b->op, sc, d[i]);
            }
        }
    } else {
        paint_shade_row(p, y, x0, x1, b->srcbuf);
        const uint32_t *src = b->srcbuf;
        bool unb = op_is_unbounded(b->op);
        for (int i = 0; i < n; i++) {
            uint32_t c = cov[i];
            if (c == 0 && !unb) continue;
            uint32_t s = src[i];
            uint32_t cc = ga == 255 ? c : mul255(c, ga);
            if (cc != 255) s = cc == 0 ? 0 : mul_px(s, cc);
            if (b->op == OP_SOURCE_OVER) {
                uint32_t sa = s >> 24;
                d[i] = sa == 255 ? s : add_sat(s, mul_px(d[i], 255 - sa));
            } else d[i] = comp_px(b->op, s, d[i]);
        }
    }
    IRect t = { x0, y, x1, y + 1 };
    if (irect_empty(b->touched)) b->touched = t;
    else {
        if (t.x0 < b->touched.x0) b->touched.x0 = t.x0;
        if (t.x1 > b->touched.x1) b->touched.x1 = t.x1;
        if (t.y0 < b->touched.y0) b->touched.y0 = t.y0;
        if (t.y1 > b->touched.y1) b->touched.y1 = t.y1;
    }
}
