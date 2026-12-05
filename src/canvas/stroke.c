#include "oni_canvas.h"
#include <stdlib.h>
#include <string.h>

#define PI_D 3.14159265358979323846

typedef struct { double x, y; } V2;

static void emit_poly(PolyList *out, const V2 *p, int n) {
    if (n < 3) return;
    double area = 0;
    for (int i = 0; i < n; i++) { const V2 *a = &p[i], *b = &p[(i + 1) % n]; area += a->x * b->y - b->x * a->y; }
    if (area == 0) return;
    poly_begin(out);
    if (area > 0) for (int i = 0; i < n; i++) poly_add(out, p[i].x, p[i].y);
    else for (int i = n - 1; i >= 0; i--) poly_add(out, p[i].x, p[i].y);
    poly_end(out, true);
}

/* number of segments for an arc of `ang` radians at radius r (device px) */
static int arc_steps(double r_dev, double ang) {
    if (r_dev < 0.25) r_dev = 0.25;
    double step = 2 * acos(1 - fmin(0.12 / r_dev, 0.5));
    if (step < 0.05) step = 0.05;
    int n = (int)ceil(fabs(ang) / step);
    return n < 1 ? 1 : (n > 256 ? 256 : n);
}

/* fan polygon: center + arc from angle a0 sweeping `sweep` radians */
static void emit_fan(PolyList *out, V2 c, double r, double a0, double sweep, double devscale) {
    int n = arc_steps(r * devscale, sweep);
    V2 buf[300];
    int k = 0;
    buf[k++] = c;
    for (int i = 0; i <= n; i++) {
        double a = a0 + sweep * i / n;
        buf[k].x = c.x + cos(a) * r; buf[k].y = c.y + sin(a) * r; k++;
    }
    emit_poly(out, buf, k);
}

static void emit_circle(PolyList *out, V2 c, double r, double devscale) {
    int n = arc_steps(r * devscale, 2 * PI_D);
    if (n < 8) n = 8;
    V2 *buf = malloc(sizeof(V2) * n);
    for (int i = 0; i < n; i++) { double a = 2 * PI_D * i / n; buf[i].x = c.x + cos(a) * r; buf[i].y = c.y + sin(a) * r; }
    emit_poly(out, buf, n);
    free(buf);
}

static void emit_join(PolyList *out, V2 v, V2 d0, V2 d1, double hw, int join, double miter_limit, double devscale) {
    double cross = d0.x * d1.y - d0.y * d1.x;
    double dot = d0.x * d1.x + d0.y * d1.y;
    if (fabs(cross) < 1e-9 && dot > 0) return; /* collinear */
    V2 n0 = { -d0.y, d0.x }, n1 = { -d1.y, d1.x };
    double s = cross > 0 ? -1.0 : 1.0;
    if (fabs(cross) < 1e-9) { /* 180 degree reversal */
        if (join == JOIN_ROUND) { double a0 = atan2(n0.y, n0.x); emit_fan(out, v, hw, a0, PI_D, devscale); }
        return;
    }
    V2 A = { v.x + s * n0.x * hw, v.y + s * n0.y * hw };
    V2 B = { v.x + s * n1.x * hw, v.y + s * n1.y * hw };
    if (join == JOIN_ROUND) {
        double a0 = atan2(A.y - v.y, A.x - v.x), a1 = atan2(B.y - v.y, B.x - v.x);
        double sweep = a1 - a0;
        while (sweep > PI_D) sweep -= 2 * PI_D;
        while (sweep < -PI_D) sweep += 2 * PI_D;
        emit_fan(out, v, hw, a0, sweep, devscale);
        return;
    }
    if (join == JOIN_MITER) {
        /* miter ratio = 1 / cos(phi/2), phi = turning angle; cos(phi/2) = sqrt((1+dot)/2) */
        double c2 = (1 + dot) / 2;
        if (c2 > 1e-12) {
            double ratio = 1.0 / sqrt(c2);
            if (ratio <= miter_limit) {
                V2 m = { s * (n0.x + n1.x), s * (n0.y + n1.y) };
                double ml = hypot(m.x, m.y);
                if (ml > 1e-12) {
                    V2 tip = { v.x + m.x / ml * hw * ratio, v.y + m.y / ml * hw * ratio };
                    V2 poly[4] = { v, A, tip, B };
                    emit_poly(out, poly, 4);
                    return;
                }
            }
        }
    }
    V2 tri[3] = { v, A, B };
    emit_poly(out, tri, 3);
}

static void emit_cap(PolyList *out, V2 p, V2 d, double hw, int cap, double devscale) {
    /* d = outward direction at the end */
    V2 n = { -d.y * hw, d.x * hw };
    if (cap == CAP_SQUARE) {
        V2 q[4] = { { p.x + n.x, p.y + n.y }, { p.x + n.x + d.x * hw, p.y + n.y + d.y * hw },
                    { p.x - n.x + d.x * hw, p.y - n.y + d.y * hw }, { p.x - n.x, p.y - n.y } };
        emit_poly(out, q, 4);
    } else if (cap == CAP_ROUND) {
        double a0 = atan2(n.y, n.x);
        emit_fan(out, p, hw, a0, -PI_D, devscale); /* outward half-disc only */
    }
}

/* Stroke one polyline (already deduplicated). */
static void stroke_one(const V2 *pts, int n, bool closed, double hw, const StrokeStyle *st, double devscale, PolyList *out) {
    if (n == 1) {
        if (st->cap == CAP_ROUND) emit_circle(out, pts[0], hw, devscale);
        else if (st->cap == CAP_SQUARE) { V2 q[4] = { { pts[0].x - hw, pts[0].y - hw }, { pts[0].x + hw, pts[0].y - hw }, { pts[0].x + hw, pts[0].y + hw }, { pts[0].x - hw, pts[0].y + hw } }; emit_poly(out, q, 4); }
        return;
    }
    int nseg = closed ? n : n - 1;
    V2 *dirs = malloc(sizeof(V2) * nseg);
    for (int i = 0; i < nseg; i++) {
        V2 a = pts[i], b = pts[(i + 1) % n];
        double dx = b.x - a.x, dy = b.y - a.y, l = hypot(dx, dy);
        dirs[i].x = dx / l; dirs[i].y = dy / l;
        V2 nn = { -dirs[i].y * hw, dirs[i].x * hw };
        V2 q[4] = { { a.x + nn.x, a.y + nn.y }, { b.x + nn.x, b.y + nn.y }, { b.x - nn.x, b.y - nn.y }, { a.x - nn.x, a.y - nn.y } };
        emit_poly(out, q, 4);
    }
    for (int i = 1; i < nseg; i++) emit_join(out, pts[i], dirs[i - 1], dirs[i], hw, st->join, st->miter_limit, devscale);
    if (closed) emit_join(out, pts[0], dirs[nseg - 1], dirs[0], hw, st->join, st->miter_limit, devscale);
    else if (st->cap != CAP_BUTT) {
        V2 d0 = { -dirs[0].x, -dirs[0].y };
        emit_cap(out, pts[0], d0, hw, st->cap, devscale);
        emit_cap(out, pts[n - 1], dirs[nseg - 1], hw, st->cap, devscale);
    }
    free(dirs);
}

/* ------------------------------------------------------------------ */
/* Dashing                                                              */
/* ------------------------------------------------------------------ */

typedef struct { V2 *p; int n, cap; } VBuf;
static void vb_push(VBuf *b, V2 v) {
    if (b->n >= b->cap) { b->cap = b->cap ? b->cap * 2 : 64; b->p = realloc(b->p, b->cap * sizeof(V2)); if (!b->p) abort(); }
    b->p[b->n++] = v;
}

static void emit_piece(PolyList *out, const VBuf *b) {
    if (b->n < 2) return;
    poly_begin(out);
    for (int k = 0; k < b->n; k++) poly_add(out, b->p[k].x, b->p[k].y);
    poly_end(out, false);
}

/* dash[] has an even count; entry i is "on" when i is even. */
static void dash_subpath(const V2 *pts, int n, bool closed, const double *dash, int nd, double offset, PolyList *out) {
    double total = 0;
    for (int i = 0; i < nd; i++) total += dash[i];
    if (n < 2 || total <= 0) return;
    offset = fmod(offset, total);
    if (offset < 0) offset += total;
    int idx = 0;
    while (offset >= dash[idx]) { offset -= dash[idx]; idx = (idx + 1) % nd; }
    double rem = dash[idx] - offset;

    bool started_on = !(idx & 1);
    VBuf cur = {0}, first = {0};
    bool first_held = false, first_done = false;
    int nseg = closed ? n : n - 1;
    long pieces = 0;
    if (!(idx & 1)) vb_push(&cur, pts[0]);
    for (int i = 0; i < nseg && pieces < 200000; i++) {
        V2 a = pts[i], b = pts[(i + 1) % n];
        double dx = b.x - a.x, dy = b.y - a.y, len = hypot(dx, dy), pos = 0;
        while (len - pos > rem && pieces < 200000) {
            pos += rem;
            V2 q = { a.x + dx * pos / len, a.y + dy * pos / len };
            if (!(idx & 1)) { /* an "on" entry ends here */
                vb_push(&cur, q);
                if (closed && started_on && !first_done) { free(first.p); first = cur; cur = (VBuf){0}; first_held = true; first_done = true; }
                else { emit_piece(out, &cur); cur.n = 0; }
                pieces++;
            }
            idx = (idx + 1) % nd;
            rem = dash[idx];
            if (!(idx & 1)) { cur.n = 0; vb_push(&cur, q); } /* a new "on" entry starts here */
        }
        rem -= (len - pos);
        if (!(idx & 1)) vb_push(&cur, b);
    }
    if (!(idx & 1) && cur.n >= 2) {
        if (first_held) { for (int k = 1; k < first.n; k++) vb_push(&cur, first.p[k]); first_held = false; }
        emit_piece(out, &cur);
    }
    if (first_held) emit_piece(out, &first);
    free(cur.p); free(first.p);
}

/* ------------------------------------------------------------------ */

void stroke_polys(const PolyList *in, const StrokeStyle *st, double devscale, PolyList *out) {
    double hw = st->width * 0.5;
    if (!(hw > 0) || !isfinite(hw)) return;

    PolyList dashed; poly_init(&dashed);
    const PolyList *src = in;
    double dbuf[66]; int nd = 0;
    if (st->ndash > 0 && st->dash) {
        double sum = 0; bool ok = true;
        for (int i = 0; i < st->ndash; i++) { if (st->dash[i] < 0 || !isfinite(st->dash[i])) ok = false; sum += st->dash[i]; }
        if (ok && sum > 0) {
            int cnt = st->ndash;
            for (int i = 0; i < cnt && i < 32; i++) dbuf[nd++] = st->dash[i];
            if (cnt & 1) for (int i = 0; i < cnt && nd < 64; i++) dbuf[nd++] = st->dash[i];
            V2 *tmp = NULL; int tcap = 0;
            for (int s = 0; s < in->nsub; s++) {
                int a = in->start[s], b = poly_sub_end(in, s), n = 0;
                if (b - a > tcap) { tcap = b - a; tmp = realloc(tmp, tcap * sizeof(V2)); }
                for (int i = a; i < b; i++) {
                    V2 v = { in->xy[i * 2], in->xy[i * 2 + 1] };
                    if (n > 0 && hypot(v.x - tmp[n - 1].x, v.y - tmp[n - 1].y) < 1e-9) continue;
                    tmp[n++] = v;
                }
                bool closed = in->closed[s];
                if (closed && n > 1 && hypot(tmp[0].x - tmp[n - 1].x, tmp[0].y - tmp[n - 1].y) < 1e-9) n--;
                dash_subpath(tmp, n, closed, dbuf, nd, st->dash_offset, &dashed);
            }
            free(tmp);
            src = &dashed;
        }
    }

    V2 *tmp = NULL; int tcap = 0;
    for (int s = 0; s < src->nsub; s++) {
        int a = src->start[s], b = poly_sub_end(src, s), n = 0;
        if (b - a > tcap) { tcap = b - a; tmp = realloc(tmp, tcap * sizeof(V2)); }
        for (int i = a; i < b; i++) {
            V2 v = { src->xy[i * 2], src->xy[i * 2 + 1] };
            if (!isfinite(v.x) || !isfinite(v.y)) continue;
            if (n > 0 && hypot(v.x - tmp[n - 1].x, v.y - tmp[n - 1].y) < 1e-9) continue;
            tmp[n++] = v;
        }
        bool closed = src->closed[s] != 0;
        if (closed && n > 1 && hypot(tmp[0].x - tmp[n - 1].x, tmp[0].y - tmp[n - 1].y) < 1e-9) n--;
        if (n == 0) continue;
        if (n == 1) { if (!closed && b - a < 2) continue; }
        if (n == 2 && closed) closed = false, n = 2; /* degenerate closed line: treat as open with both ends capped? Canvas joins instead; fine */
        stroke_one(tmp, n, closed && n > 2, hw, st, devscale, out);
    }
    free(tmp);
    poly_free(&dashed);
}
