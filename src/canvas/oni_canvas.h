/*
 * OniJS canvas core: a self-contained 2D software rasterizer.
 * No dependency on the JS engine or the windowing layer.
 *
 * Pixel format: premultiplied RGBA, bytes in memory are R,G,B,A (little-endian
 * uint32 = A<<24 | B<<16 | G<<8 | R). This matches SDL_PIXELFORMAT_RGBA32.
 */
#ifndef ONI_CANVAS_H
#define ONI_CANVAS_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <math.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/* Math                                                                 */
/* ------------------------------------------------------------------ */

typedef struct { double a, b, c, d, e, f; } Mat; /* x' = a*x + c*y + e ; y' = b*x + d*y + f */

static inline Mat mat_identity(void) { Mat m = {1, 0, 0, 1, 0, 0}; return m; }
static inline Mat mat_mul(Mat A, Mat B) { /* A * B : B is applied first */
    Mat r;
    r.a = A.a * B.a + A.c * B.b;
    r.b = A.b * B.a + A.d * B.b;
    r.c = A.a * B.c + A.c * B.d;
    r.d = A.b * B.c + A.d * B.d;
    r.e = A.a * B.e + A.c * B.f + A.e;
    r.f = A.b * B.e + A.d * B.f + A.f;
    return r;
}
static inline double mat_det(Mat m) { return m.a * m.d - m.b * m.c; }
static inline bool mat_invert(Mat m, Mat *out) {
    double det = mat_det(m);
    if (det == 0 || !isfinite(det)) return false;
    double id = 1.0 / det;
    out->a = m.d * id;
    out->b = -m.b * id;
    out->c = -m.c * id;
    out->d = m.a * id;
    out->e = (m.c * m.f - m.d * m.e) * id;
    out->f = (m.b * m.e - m.a * m.f) * id;
    return true;
}
static inline void mat_apply(Mat m, double x, double y, double *ox, double *oy) {
    *ox = m.a * x + m.c * y + m.e;
    *oy = m.b * x + m.d * y + m.f;
}
/* approximate uniform scale factor of a matrix */
static inline double mat_scale(Mat m) { return sqrt(fabs(mat_det(m))); }
static inline double mat_maxscale(Mat m) {
    double s1 = hypot(m.a, m.b), s2 = hypot(m.c, m.d);
    return s1 > s2 ? s1 : s2;
}

typedef struct { int x0, y0, x1, y1; } IRect; /* half-open */
static inline bool irect_empty(IRect r) { return r.x1 <= r.x0 || r.y1 <= r.y0; }
static inline IRect irect_isect(IRect a, IRect b) {
    IRect r = { a.x0 > b.x0 ? a.x0 : b.x0, a.y0 > b.y0 ? a.y0 : b.y0,
                a.x1 < b.x1 ? a.x1 : b.x1, a.y1 < b.y1 ? a.y1 : b.y1 };
    return r;
}

/* ------------------------------------------------------------------ */
/* Pixmap                                                               */
/* ------------------------------------------------------------------ */

typedef struct Pixmap {
    int w, h;
    uint32_t *px; /* premultiplied RGBA8, stride == w */
    int refs;
    IRect dirty;  /* region touched since last clear_dirty (for present-on-demand) */
} Pixmap;

Pixmap *pixmap_new(int w, int h);              /* zeroed (transparent black) */
Pixmap *pixmap_from_rgba(int w, int h, const uint8_t *straight_rgba); /* converts to premultiplied */
Pixmap *pixmap_clone(const Pixmap *src);
void pixmap_retain(Pixmap *p);
void pixmap_release(Pixmap *p);
void pixmap_mark_dirty(Pixmap *p, IRect r);
void pixmap_clear_dirty(Pixmap *p);
/* un/premultiply helpers (straight RGBA8 <-> premultiplied) */
void pixmap_read_straight(const Pixmap *p, int x, int y, int w, int h, uint8_t *out); /* out-of-range = 0 */
void pixmap_write_straight(Pixmap *p, int x, int y, int w, int h, const uint8_t *in, IRect clip);

/* ------------------------------------------------------------------ */
/* Path                                                                 */
/* ------------------------------------------------------------------ */

enum { PC_MOVE = 0, PC_LINE = 1, PC_CUBIC = 2, PC_CLOSE = 3 };

typedef struct Path {
    uint8_t *cmd;
    double *pt;     /* MOVE:1 pt, LINE:1 pt, CUBIC:3 pts, CLOSE:0 */
    int ncmd, cmdcap, npt, ptcap;
    double sx, sy;  /* current subpath start */
    double cx, cy;  /* current point */
    bool has_cur;
} Path;

void path_init(Path *p);
void path_free(Path *p);
void path_clear(Path *p);
void path_copy(Path *dst, const Path *src);
void path_append(Path *dst, const Path *src, const Mat *m); /* m may be NULL */
void path_transform(Path *p, const Mat *m);          /* in place */
bool path_from_svg(Path *p, const char *d);          /* SVG path data string; false on syntax error */
void path_move_to(Path *p, double x, double y);
void path_line_to(Path *p, double x, double y);
void path_quad_to(Path *p, double cpx, double cpy, double x, double y);
void path_cubic_to(Path *p, double c1x, double c1y, double c2x, double c2y, double x, double y);
void path_close(Path *p);
void path_rect(Path *p, double x, double y, double w, double h);
/* radii: 8 doubles = tl.x tl.y tr.x tr.y br.x br.y bl.x bl.y */
void path_round_rect(Path *p, double x, double y, double w, double h, const double *radii);
/* returns false when radius is negative (caller should throw IndexSizeError) */
bool path_arc(Path *p, double x, double y, double r, double a0, double a1, bool ccw);
bool path_arc_to(Path *p, double x1, double y1, double x2, double y2, double r);
bool path_ellipse(Path *p, double x, double y, double rx, double ry, double rot, double a0, double a1, bool ccw);
bool path_is_empty(const Path *p);

/* Polyline list (flattened path) */
typedef struct PolyList {
    double *xy;       /* 2 doubles per point */
    int npts, ptcap;
    int *start;       /* start index (in points) per subpath */
    uint8_t *closed;
    int nsub, subcap;
} PolyList;

void poly_init(PolyList *pl);
void poly_free(PolyList *pl);
void poly_clear(PolyList *pl);
void poly_begin(PolyList *pl);
void poly_add(PolyList *pl, double x, double y);
void poly_end(PolyList *pl, bool closed);
static inline int poly_sub_end(const PolyList *pl, int i) { return i + 1 < pl->nsub ? pl->start[i + 1] : pl->npts; }

/* Flatten path with matrix applied; tol in output units. */
void path_flatten(const Path *p, const Mat *m, double tol, PolyList *out);
bool path_bounds(const Path *p, double *x0, double *y0, double *x1, double *y1);

/* ------------------------------------------------------------------ */
/* Stroker                                                              */
/* ------------------------------------------------------------------ */

enum { CAP_BUTT = 0, CAP_ROUND = 1, CAP_SQUARE = 2 };
enum { JOIN_MITER = 0, JOIN_ROUND = 1, JOIN_BEVEL = 2 };

typedef struct StrokeStyle {
    double width, miter_limit;
    int cap, join;
    const double *dash; int ndash; double dash_offset;
} StrokeStyle;

/*
 * Stroke a flattened (user-space) polyline set. Output: set of consistently
 * oriented closed polygons (user space) to be filled with the non-zero rule.
 * `devscale` = approximate user->device scale (used to choose curve segment counts).
 */
void stroke_polys(const PolyList *in, const StrokeStyle *st, double devscale, PolyList *out);

/* ------------------------------------------------------------------ */
/* Rasterizer                                                           */
/* ------------------------------------------------------------------ */

enum { FILL_NONZERO = 0, FILL_EVENODD = 1 };

/* Called once per scanline: coverage[0..x1-x0) (0..255) for pixels [x0,x1) on row y. */
typedef void (*RowFn)(void *ud, int y, int x0, int x1, const uint8_t *cov);

/*
 * Fill device-space polygons (all subpaths implicitly closed).
 * If `unbounded`, rows and columns of the whole clip rect are emitted (needed by
 * compositing modes such as copy/source-in/destination-in that clear outside the shape).
 */
void raster_fill(const PolyList *pl, int rule, IRect clip, bool unbounded, RowFn fn, void *ud);
/* device-space bbox of polylist (floored/ceiled) */
IRect poly_ibounds(const PolyList *pl);

/* ------------------------------------------------------------------ */
/* Color / gradients / paint                                            */
/* ------------------------------------------------------------------ */

typedef struct { float r, g, b, a; } ColorF; /* straight (non-premultiplied), 0..1 */

/* Parse CSS color. Returns false if invalid. */
bool css_parse_color(const char *s, ColorF *out);
/* canonical serialization per canvas spec: "#rrggbb" or "rgba(r, g, b, a)" */
void css_color_to_string(ColorF c, char *buf, size_t n);
uint32_t color_premul_u32(ColorF c);

typedef struct GradStop { float off; ColorF c; } GradStop;

typedef enum { GRAD_LINEAR, GRAD_RADIAL, GRAD_CONIC } GradKind;

typedef struct Gradient {
    int refs;
    GradKind kind;
    double v[6];            /* linear: x0 y0 x1 y1 ; radial: x0 y0 r0 x1 y1 r1 ; conic: cx cy angle */
    GradStop *stops; int nstops, stopcap;
    bool sorted;
    uint32_t *lut;          /* GRAD_LUT_N premultiplied entries, built lazily */
} Gradient;
#define GRAD_LUT_N 1024

Gradient *gradient_new(GradKind k, const double *v);
void gradient_retain(Gradient *g);
void gradient_release(Gradient *g);
void gradient_add_stop(Gradient *g, float off, ColorF c);

enum { REPEAT_XY = 0, REPEAT_X = 1, REPEAT_Y = 2, REPEAT_NONE = 3 };

typedef enum { PAINT_SOLID, PAINT_GRADIENT, PAINT_IMAGE } PaintKind;

typedef struct Paint {
    PaintKind kind;
    uint32_t solid;        /* premultiplied */
    Gradient *grad;
    Pixmap *img;
    IRect src;             /* image sampling region (for drawImage), whole image for patterns */
    int repeat;            /* REPEAT_* ; only for patterns */
    bool is_pattern;
    bool smooth;           /* bilinear when true */
    int smooth_quality;    /* 0 low, 1 medium, 2 high */
    Mat inv;               /* device -> paint space (user space for gradients, image px for images) */
} Paint;

/* Fill a row of premultiplied pixels for device row y, pixels [x0,x1). */
void paint_shade_row(const Paint *p, int y, int x0, int x1, uint32_t *out);

/* ------------------------------------------------------------------ */
/* Compositing                                                          */
/* ------------------------------------------------------------------ */

typedef enum {
    OP_SOURCE_OVER = 0, OP_SOURCE_IN, OP_SOURCE_OUT, OP_SOURCE_ATOP,
    OP_DESTINATION_OVER, OP_DESTINATION_IN, OP_DESTINATION_OUT, OP_DESTINATION_ATOP,
    OP_LIGHTER, OP_COPY, OP_XOR,
    OP_MULTIPLY, OP_SCREEN, OP_OVERLAY, OP_DARKEN, OP_LIGHTEN, OP_COLOR_DODGE,
    OP_COLOR_BURN, OP_HARD_LIGHT, OP_SOFT_LIGHT, OP_DIFFERENCE, OP_EXCLUSION,
    OP_HUE, OP_SATURATION, OP_COLOR, OP_LUMINOSITY,
    OP__COUNT
} CompositeOp;

const char *op_name(CompositeOp op);
bool op_from_name(const char *s, CompositeOp *out);
/* ops that also modify pixels outside the shape (copy, source-in, ...) */
bool op_is_unbounded(CompositeOp op);

/* Clip mask (refcounted, shared across save/restore) */
typedef struct ClipMask {
    int refs;
    IRect r;       /* area covered by the mask */
    uint8_t *a;    /* (r.x1-r.x0)*(r.y1-r.y0) */
} ClipMask;
ClipMask *clipmask_retain(ClipMask *m);
void clipmask_release(ClipMask *m);

typedef struct BlitCtx {
    Pixmap *dst;
    IRect clip;
    ClipMask *mask;     /* may be NULL */
    Paint paint;
    CompositeOp op;
    uint8_t alpha;      /* globalAlpha 0..255 */
    IRect touched;      /* accumulates pixels written */
    /* scratch */
    uint32_t *srcbuf; uint8_t *covbuf; int bufcap;
} BlitCtx;

void blit_init(BlitCtx *b);
void blit_free(BlitCtx *b);
void blit_row(void *ud, int y, int x0, int x1, const uint8_t *cov); /* RowFn */

/* Coverage-mask sink (A8) used for clipping and shadows */
typedef struct MaskSink { uint8_t *a; IRect r; } MaskSink;
void masksink_row(void *ud, int y, int x0, int x1, const uint8_t *cov); /* RowFn */

/* Box blur approximation of gaussian on an A8 buffer. sigma in pixels. */
void blur_a8(uint8_t *a, int w, int h, double sigma);

/* ------------------------------------------------------------------ */
/* Fonts / text                                                         */
/* ------------------------------------------------------------------ */

typedef struct FontFace FontFace;

/* Register a font from memory (data is copied unless `static_data`). Returns face or NULL. */
FontFace *font_register(const char *family, int weight, bool italic, const uint8_t *data, size_t len, bool static_data);
FontFace *font_register_file(const char *family, int weight, bool italic, const char *path);
/* Resolve a CSS family list ("Arial, sans-serif") + weight/style to a face. Never NULL once builtin fonts are installed. */
FontFace *font_match(const char *family_list, int weight, bool italic);
void font_install_builtin(void);
bool font_face_italic(const FontFace *f);
int font_face_weight(const FontFace *f);
/* Try to load system fonts lazily by family name; returns true if something new was registered. */
bool font_try_system(const char *family);

typedef struct CssFont {
    char family[256];
    double size;      /* px */
    int weight;
    bool italic;
    bool small_caps;
} CssFont;
bool css_parse_font(const char *s, CssFont *out);

typedef struct TextMetrics {
    double width;
    double left, right, ascent, descent; /* actualBoundingBox*: left is positive toward the left of the origin */
    double font_ascent, font_descent;
    double em_ascent, em_descent, hanging, alphabetic, ideographic;
} TextMetrics;

void text_measure(FontFace *f, double size, const char *utf8, double letter_spacing, double word_spacing, bool kerning, bool small_caps, TextMetrics *out);
/* Append glyph outlines for the string to path (user space, baseline origin at ox,oy, y down). Returns advance width. */
double text_to_path(FontFace *f, double size, const char *utf8, double ox, double oy, double letter_spacing, double word_spacing, bool kerning, bool small_caps, Path *out);

/* ------------------------------------------------------------------ */
/* Drawing context (the state machine behind CanvasRenderingContext2D)  */
/* ------------------------------------------------------------------ */

typedef struct Style {
    int kind;          /* 0 = color, 1 = gradient, 2 = pattern */
    ColorF color;
    Gradient *grad;
    struct PatternData *pat;
} Style;

typedef struct PatternData {
    int refs;
    Pixmap *img;
    int repeat;
    Mat transform;
} PatternData;
PatternData *pattern_new(Pixmap *img, int repeat);
void pattern_retain(PatternData *p);
void pattern_release(PatternData *p);

void style_set_color(Style *s, ColorF c);
void style_set_gradient(Style *s, Gradient *g);
void style_set_pattern(Style *s, PatternData *p);
void style_copy(Style *dst, const Style *src);
void style_release(Style *s);

typedef struct DrawState {
    Mat ctm;
    Style fill, stroke;
    double global_alpha;
    CompositeOp op;
    StrokeStyle ss;       /* .dash points into dashbuf */
    double dashbuf[32]; int ndash_stored;
    double line_dash_set[32]; int line_dash_n; /* the user-visible setLineDash list */
    ColorF shadow_color; double shadow_blur, shadow_ox, shadow_oy;
    bool smoothing; int smoothing_quality;
    IRect clip; ClipMask *mask;
    /* text */
    char font_str[256]; CssFont font;
    int text_align;     /* 0 start 1 end 2 left 3 right 4 center */
    int text_baseline;  /* 0 alphabetic 1 top 2 hanging 3 middle 4 ideographic 5 bottom */
    int direction;      /* 0 ltr 1 rtl 2 inherit */
    double letter_spacing, word_spacing;
    bool kerning;
    char filter[256];
    char font_stretch[32];
    char variant_caps[32];
    char text_rendering[32];
} DrawState;

bool css_validate_filter(const char *s);

typedef struct Canvas2D {
    Pixmap *pm;
    DrawState st;
    DrawState *stack; int nstack, stackcap;
    Path path;           /* current default path, user space as at construction time */
    BlitCtx blit;
    bool opaque;         /* alpha:false */
} Canvas2D;

void c2d_init(Canvas2D *c, Pixmap *pm);
void c2d_free(Canvas2D *c);
void c2d_reset(Canvas2D *c);           /* resets state + path (used when canvas resized) */
void c2d_set_pixmap(Canvas2D *c, Pixmap *pm);
void c2d_save(Canvas2D *c);
void c2d_restore(Canvas2D *c);

void c2d_fill_path(Canvas2D *c, const Path *p, int rule);
void c2d_stroke_path(Canvas2D *c, const Path *p);
void c2d_clip_path(Canvas2D *c, const Path *p, int rule);
bool c2d_point_in_path(Canvas2D *c, const Path *p, double x, double y, int rule);
bool c2d_point_in_stroke(Canvas2D *c, const Path *p, double x, double y);
void c2d_fill_rect(Canvas2D *c, double x, double y, double w, double h);
void c2d_stroke_rect(Canvas2D *c, double x, double y, double w, double h);
void c2d_clear_rect(Canvas2D *c, double x, double y, double w, double h);
/* dest rect (dx,dy,dw,dh) in user space, source rect in image pixels */
void c2d_draw_image(Canvas2D *c, Pixmap *img, double sx, double sy, double sw, double sh,
                    double dx, double dy, double dw, double dh);
void c2d_fill_text(Canvas2D *c, const char *utf8, double x, double y, double max_width, bool stroke);
void c2d_measure_text(Canvas2D *c, const char *utf8, TextMetrics *out);
bool c2d_set_font(Canvas2D *c, const char *s);
void c2d_set_line_dash(Canvas2D *c, const double *d, int n);

#ifdef __cplusplus
}
#endif
#endif
