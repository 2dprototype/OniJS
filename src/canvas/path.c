#include "oni_canvas.h"
#include <stdlib.h>
#include <string.h>

#define M_PI_D 3.14159265358979323846

/* ------------------------------------------------------------------ */
static void *xrealloc(void *p, size_t n) {
    void *q = realloc(p, n);
    if (!q) abort();
    return q;
}

void path_init(Path *p) { memset(p, 0, sizeof *p); }
void path_free(Path *p) { free(p->cmd); free(p->pt); memset(p, 0, sizeof *p); }
void path_clear(Path *p) { p->ncmd = 0; p->npt = 0; p->has_cur = false; }

void path_copy(Path *dst, const Path *src) {
    path_clear(dst);
    if (src->ncmd > dst->cmdcap) { dst->cmdcap = src->ncmd; dst->cmd = xrealloc(dst->cmd, dst->cmdcap); }
    if (src->npt * 2 > dst->ptcap) { dst->ptcap = src->npt * 2; dst->pt = xrealloc(dst->pt, dst->ptcap * sizeof(double)); }
    memcpy(dst->cmd, src->cmd, src->ncmd);
    memcpy(dst->pt, src->pt, (size_t)src->npt * 2 * sizeof(double));
    dst->ncmd = src->ncmd; dst->npt = src->npt;
    dst->sx = src->sx; dst->sy = src->sy; dst->cx = src->cx; dst->cy = src->cy; dst->has_cur = src->has_cur;
}

static void push_cmd(Path *p, int c) {
    if (p->ncmd >= p->cmdcap) { p->cmdcap = p->cmdcap ? p->cmdcap * 2 : 32; p->cmd = xrealloc(p->cmd, p->cmdcap); }
    p->cmd[p->ncmd++] = (uint8_t)c;
}
static void push_pt(Path *p, double x, double y) {
    if ((p->npt + 1) * 2 > p->ptcap) { p->ptcap = p->ptcap ? p->ptcap * 2 : 64; p->pt = xrealloc(p->pt, p->ptcap * sizeof(double)); }
    p->pt[p->npt * 2] = x; p->pt[p->npt * 2 + 1] = y; p->npt++;
}

static inline bool finite2(double a, double b) { return isfinite(a) && isfinite(b); }

void path_move_to(Path *p, double x, double y) {
    if (!finite2(x, y)) return;
    /* collapse consecutive move_to */
    if (p->ncmd > 0 && p->cmd[p->ncmd - 1] == PC_MOVE) {
        p->pt[(p->npt - 1) * 2] = x; p->pt[(p->npt - 1) * 2 + 1] = y;
    } else { push_cmd(p, PC_MOVE); push_pt(p, x, y); }
    p->sx = p->cx = x; p->sy = p->cy = y; p->has_cur = true;
}

static void ensure_subpath(Path *p, double x, double y) {
    if (!p->has_cur) { path_move_to(p, x, y); return; }
    if (p->ncmd > 0 && p->cmd[p->ncmd - 1] == PC_CLOSE) {
        push_cmd(p, PC_MOVE); push_pt(p, p->sx, p->sy);
    }
}

void path_line_to(Path *p, double x, double y) {
    if (!finite2(x, y)) return;
    if (!p->has_cur) { path_move_to(p, x, y); return; }
    ensure_subpath(p, x, y);
    push_cmd(p, PC_LINE); push_pt(p, x, y);
    p->cx = x; p->cy = y;
}

void path_cubic_to(Path *p, double c1x, double c1y, double c2x, double c2y, double x, double y) {
    if (!finite2(c1x, c1y) || !finite2(c2x, c2y) || !finite2(x, y)) return;
    if (!p->has_cur) path_move_to(p, c1x, c1y);
    ensure_subpath(p, c1x, c1y);
    push_cmd(p, PC_CUBIC); push_pt(p, c1x, c1y); push_pt(p, c2x, c2y); push_pt(p, x, y);
    p->cx = x; p->cy = y;
}

void path_quad_to(Path *p, double cpx, double cpy, double x, double y) {
    if (!finite2(cpx, cpy) || !finite2(x, y)) return;
    if (!p->has_cur) path_move_to(p, cpx, cpy);
    ensure_subpath(p, cpx, cpy);
    double x0 = p->cx, y0 = p->cy;
    path_cubic_to(p, x0 + 2.0 / 3.0 * (cpx - x0), y0 + 2.0 / 3.0 * (cpy - y0),
                  x + 2.0 / 3.0 * (cpx - x), y + 2.0 / 3.0 * (cpy - y), x, y);
}

void path_close(Path *p) {
    if (!p->has_cur || p->ncmd == 0) return;
    if (p->cmd[p->ncmd - 1] == PC_CLOSE) return;
    push_cmd(p, PC_CLOSE);
    p->cx = p->sx; p->cy = p->sy;
}

void path_rect(Path *p, double x, double y, double w, double h) {
    if (!finite2(x, y) || !finite2(w, h)) return;
    path_move_to(p, x, y);
    path_line_to(p, x + w, y);
    path_line_to(p, x + w, y + h);
    path_line_to(p, x, y + h);
    path_close(p);
    /* spec: new subpath starts at (x,y) */
    ensure_subpath(p, x, y);
}

void path_append(Path *dst, const Path *src, const Mat *m) {
    int pi = 0;
    for (int i = 0; i < src->ncmd; i++) {
        double x[3], y[3];
        switch (src->cmd[i]) {
        case PC_MOVE:
            x[0] = src->pt[pi * 2]; y[0] = src->pt[pi * 2 + 1]; pi++;
            if (m) mat_apply(*m, x[0], y[0], &x[0], &y[0]);
            /* force a real move (don't collapse into previous subpath) */
            push_cmd(dst, PC_MOVE); push_pt(dst, x[0], y[0]);
            dst->sx = dst->cx = x[0]; dst->sy = dst->cy = y[0]; dst->has_cur = true;
            break;
        case PC_LINE:
            x[0] = src->pt[pi * 2]; y[0] = src->pt[pi * 2 + 1]; pi++;
            if (m) mat_apply(*m, x[0], y[0], &x[0], &y[0]);
            push_cmd(dst, PC_LINE); push_pt(dst, x[0], y[0]); dst->cx = x[0]; dst->cy = y[0];
            break;
        case PC_CUBIC:
            for (int k = 0; k < 3; k++) {
                x[k] = src->pt[pi * 2]; y[k] = src->pt[pi * 2 + 1]; pi++;
                if (m) mat_apply(*m, x[k], y[k], &x[k], &y[k]);
            }
            push_cmd(dst, PC_CUBIC);
            for (int k = 0; k < 3; k++) push_pt(dst, x[k], y[k]);
            dst->cx = x[2]; dst->cy = y[2];
            break;
        case PC_CLOSE:
            push_cmd(dst, PC_CLOSE); dst->cx = dst->sx; dst->cy = dst->sy;
            break;
        }
    }
}

bool path_is_empty(const Path *p) { return p->ncmd == 0; }

/* ------------------------------------------------------------------ */
/* Arcs                                                                 */
/* ------------------------------------------------------------------ */

/* append cubic approximating the unit-circle arc [t0,t1] (|t1-t0| <= pi/2) mapped through m */
static void unit_arc_seg(Path *p, double t0, double t1, const Mat *m) {
    double k = 4.0 / 3.0 * tan((t1 - t0) / 4.0);
    double c0 = cos(t0), s0 = sin(t0), c1 = cos(t1), s1 = sin(t1);
    double px[3], py[3];
    mat_apply(*m, c0 - k * s0, s0 + k * c0, &px[0], &py[0]);
    mat_apply(*m, c1 + k * s1, s1 - k * c1, &px[1], &py[1]);
    mat_apply(*m, c1, s1, &px[2], &py[2]);
    path_cubic_to(p, px[0], py[0], px[1], py[1], px[2], py[2]);
}

bool path_ellipse(Path *p, double x, double y, double rx, double ry, double rot, double a0, double a1, bool ccw) {
    if (!finite2(x, y) || !finite2(rx, ry) || !finite2(rot, a0) || !isfinite(a1)) return true;
    if (rx < 0 || ry < 0) return false;
    double delta;
    if (!ccw) {
        if (a1 - a0 >= 2 * M_PI_D) delta = 2 * M_PI_D;
        else { delta = fmod(a1 - a0, 2 * M_PI_D); if (delta < 0) delta += 2 * M_PI_D; }
    } else {
        if (a0 - a1 >= 2 * M_PI_D) delta = -2 * M_PI_D;
        else { delta = fmod(a1 - a0, 2 * M_PI_D); if (delta > 0) delta -= 2 * M_PI_D; }
    }
    Mat m = { cos(rot) * rx, sin(rot) * rx, -sin(rot) * ry, cos(rot) * ry, x, y };
    double sx, sy;
    mat_apply(m, cos(a0), sin(a0), &sx, &sy);
    if (!p->has_cur) path_move_to(p, sx, sy); else path_line_to(p, sx, sy);
    if (rx == 0 || ry == 0 || delta == 0) { 
        double ex, ey; mat_apply(m, cos(a0 + delta), sin(a0 + delta), &ex, &ey);
        path_line_to(p, ex, ey);
        return true;
    }
    int nseg = (int)ceil(fabs(delta) / (M_PI_D / 2) - 1e-9);
    if (nseg < 1) nseg = 1;
    double step = delta / nseg;
    for (int i = 0; i < nseg; i++) unit_arc_seg(p, a0 + step * i, a0 + step * (i + 1), &m);
    return true;
}

bool path_arc(Path *p, double x, double y, double r, double a0, double a1, bool ccw) {
    if (r < 0 && isfinite(r)) return false;
    return path_ellipse(p, x, y, r, r, 0, a0, a1, ccw);
}

bool path_arc_to(Path *p, double x1, double y1, double x2, double y2, double r) {
    if (!finite2(x1, y1) || !finite2(x2, y2) || !isfinite(r)) return true;
    if (r < 0) return false;
    if (!p->has_cur) path_move_to(p, x1, y1);
    ensure_subpath(p, x1, y1);
    double x0 = p->cx, y0 = p->cy;
    if ((x0 == x1 && y0 == y1) || (x1 == x2 && y1 == y2) || r == 0) { path_line_to(p, x1, y1); return true; }
    double v1x = x0 - x1, v1y = y0 - y1, v2x = x2 - x1, v2y = y2 - y1;
    double l1 = hypot(v1x, v1y), l2 = hypot(v2x, v2y);
    v1x /= l1; v1y /= l1; v2x /= l2; v2y /= l2;
    double cosT = v1x * v2x + v1y * v2y;
    double sinT = v1x * v2y - v1y * v2x;
    if (fabs(sinT) < 1e-12) { path_line_to(p, x1, y1); return true; }
    double dist = r * (1 + cosT) / fabs(sinT);
    double t1x = x1 + v1x * dist, t1y = y1 + v1y * dist;
    double t2x = x1 + v2x * dist, t2y = y1 + v2y * dist;
    double bx = v1x + v2x, by = v1y + v2y, bl = hypot(bx, by);
    bx /= bl; by /= bl;
    double sh = sqrt(fmax(0.0, (1 - cosT) / 2));
    double cd = r / sh;
    double cx = x1 + bx * cd, cy = y1 + by * cd;
    double a0 = atan2(t1y - cy, t1x - cx), a1 = atan2(t2y - cy, t2x - cx);
    double turn = (x1 - x0) * (y2 - y1) - (y1 - y0) * (x2 - x1); /* >0: clockwise on screen */
    path_line_to(p, t1x, t1y);
    path_arc(p, cx, cy, r, a0, a1, turn < 0);
    return true;
}

static void corner(Path *p, double x0, double y0, double cx, double cy, double x1, double y1) {
    /* quarter-ellipse corner from (x0,y0) to (x1,y1) with the "corner" point (cx,cy) */
    const double k = 0.5522847498307936;
    path_cubic_to(p, x0 + (cx - x0) * k, y0 + (cy - y0) * k, x1 + (cx - x1) * k, y1 + (cy - y1) * k, x1, y1);
}

void path_round_rect(Path *p, double x, double y, double w, double h, const double *r) {
    if (!finite2(x, y) || !finite2(w, h)) return;
    double R[8]; memcpy(R, r, sizeof R);
    if (w < 0) { x += w; w = -w;   /* mirror left/right */
        double t[8] = { R[2], R[3], R[0], R[1], R[6], R[7], R[4], R[5] };
        memcpy(R, t, sizeof R);
    }
    if (h < 0) { y += h; h = -h;   /* mirror top/bottom */
        double t[8] = { R[6], R[7], R[4], R[5], R[2], R[3], R[0], R[1] };
        memcpy(R, t, sizeof R);
    }
    double tlx = R[0], tly = R[1], trx = R[2], try_ = R[3], brx = R[4], bry = R[5], blx = R[6], bly = R[7];
    double scale = 1;
    double s;
    if (tlx + trx > 0 && (s = w / (tlx + trx)) < scale) scale = s;
    if (blx + brx > 0 && (s = w / (blx + brx)) < scale) scale = s;
    if (tly + bly > 0 && (s = h / (tly + bly)) < scale) scale = s;
    if (try_ + bry > 0 && (s = h / (try_ + bry)) < scale) scale = s;
    if (scale < 1) { tlx *= scale; tly *= scale; trx *= scale; try_ *= scale; brx *= scale; bry *= scale; blx *= scale; bly *= scale; }
    path_move_to(p, x + tlx, y);
    path_line_to(p, x + w - trx, y);
    corner(p, x + w - trx, y, x + w, y, x + w, y + try_);
    path_line_to(p, x + w, y + h - bry);
    corner(p, x + w, y + h - bry, x + w, y + h, x + w - brx, y + h);
    path_line_to(p, x + blx, y + h);
    corner(p, x + blx, y + h, x, y + h, x, y + h - bly);
    path_line_to(p, x, y + tly);
    corner(p, x, y + tly, x, y, x + tlx, y);
    path_close(p);
    ensure_subpath(p, x, y);
}

bool path_bounds(const Path *p, double *x0, double *y0, double *x1, double *y1) {
    if (p->npt == 0) return false;
    double minx = INFINITY, miny = INFINITY, maxx = -INFINITY, maxy = -INFINITY;
    for (int i = 0; i < p->npt; i++) {
        double x = p->pt[i * 2], y = p->pt[i * 2 + 1];
        if (x < minx) minx = x; if (x > maxx) maxx = x;
        if (y < miny) miny = y; if (y > maxy) maxy = y;
    }
    *x0 = minx; *y0 = miny; *x1 = maxx; *y1 = maxy;
    return true;
}

/* ------------------------------------------------------------------ */
/* PolyList                                                             */
/* ------------------------------------------------------------------ */

void poly_init(PolyList *pl) { memset(pl, 0, sizeof *pl); }
void poly_free(PolyList *pl) { free(pl->xy); free(pl->start); free(pl->closed); memset(pl, 0, sizeof *pl); }
void poly_clear(PolyList *pl) { pl->npts = 0; pl->nsub = 0; }

void poly_begin(PolyList *pl) {
    if (pl->nsub >= pl->subcap) {
        pl->subcap = pl->subcap ? pl->subcap * 2 : 16;
        pl->start = xrealloc(pl->start, pl->subcap * sizeof(int));
        pl->closed = xrealloc(pl->closed, pl->subcap);
    }
    pl->start[pl->nsub] = pl->npts;
    pl->closed[pl->nsub] = 0;
    pl->nsub++;
}
void poly_add(PolyList *pl, double x, double y) {
    if (pl->npts >= pl->ptcap) { pl->ptcap = pl->ptcap ? pl->ptcap * 2 : 128; pl->xy = xrealloc(pl->xy, pl->ptcap * 2 * sizeof(double)); }
    pl->xy[pl->npts * 2] = x; pl->xy[pl->npts * 2 + 1] = y; pl->npts++;
}
void poly_end(PolyList *pl, bool closed) {
    if (pl->nsub == 0) return;
    int s = pl->start[pl->nsub - 1];
    if (pl->npts - s < 2 && !closed) { pl->npts = s; pl->nsub--; return; } /* lone moveTo: drop */
    pl->closed[pl->nsub - 1] = closed ? 1 : 0;
}

static void flatten_cubic(PolyList *pl, double x0, double y0, double x1, double y1, double x2, double y2,
                          double x3, double y3, double tol) {
    double dd0x = x0 - 2 * x1 + x2, dd0y = y0 - 2 * y1 + y2;
    double dd1x = x1 - 2 * x2 + x3, dd1y = y1 - 2 * y2 + y3;
    double m0 = dd0x * dd0x + dd0y * dd0y, m1 = dd1x * dd1x + dd1y * dd1y;
    double M = sqrt(m0 > m1 ? m0 : m1);
    int n = (int)ceil(sqrt(0.75 * M / tol));
    if (n < 1) n = 1;
    if (n > 500) n = 500;
    if (n == 1) { poly_add(pl, x3, y3); return; }
    double dt = 1.0 / n;
    for (int i = 1; i < n; i++) {
        double t = i * dt, mt = 1 - t;
        double a = mt * mt * mt, b = 3 * mt * mt * t, c = 3 * mt * t * t, d = t * t * t;
        poly_add(pl, a * x0 + b * x1 + c * x2 + d * x3, a * y0 + b * y1 + c * y2 + d * y3);
    }
    poly_add(pl, x3, y3);
}

void path_flatten(const Path *p, const Mat *m, double tol, PolyList *out) {
    Mat id = mat_identity();
    if (!m) m = &id;
    int pi = 0;
    bool open = false;
    double cx = 0, cy = 0, sx = 0, sy = 0;
    for (int i = 0; i < p->ncmd; i++) {
        switch (p->cmd[i]) {
        case PC_MOVE:
            if (open) poly_end(out, false);
            mat_apply(*m, p->pt[pi * 2], p->pt[pi * 2 + 1], &cx, &cy); pi++;
            sx = cx; sy = cy;
            poly_begin(out); poly_add(out, cx, cy); open = true;
            break;
        case PC_LINE:
            mat_apply(*m, p->pt[pi * 2], p->pt[pi * 2 + 1], &cx, &cy); pi++;
            poly_add(out, cx, cy);
            break;
        case PC_CUBIC: {
            double x1, y1, x2, y2, x3, y3;
            mat_apply(*m, p->pt[pi * 2], p->pt[pi * 2 + 1], &x1, &y1); pi++;
            mat_apply(*m, p->pt[pi * 2], p->pt[pi * 2 + 1], &x2, &y2); pi++;
            mat_apply(*m, p->pt[pi * 2], p->pt[pi * 2 + 1], &x3, &y3); pi++;
            flatten_cubic(out, cx, cy, x1, y1, x2, y2, x3, y3, tol);
            cx = x3; cy = y3;
            break; }
        case PC_CLOSE:
            if (open) { poly_end(out, true); open = false; }
            cx = sx; cy = sy;
            break;
        }
    }
    if (open) poly_end(out, false);
}

void path_transform(Path *p, const Mat *m) {
    for (int i = 0; i < p->npt; i++) {
        double x, y; mat_apply(*m, p->pt[i * 2], p->pt[i * 2 + 1], &x, &y);
        p->pt[i * 2] = x; p->pt[i * 2 + 1] = y;
    }
    mat_apply(*m, p->sx, p->sy, &p->sx, &p->sy);
    mat_apply(*m, p->cx, p->cy, &p->cx, &p->cy);
}

/* ------------------------------------------------------------------ */
/* SVG path data                                                        */
/* ------------------------------------------------------------------ */

static const char *svg_ws(const char *s) { while (*s == ' ' || *s == ',' || *s == '\t' || *s == '\n' || *s == '\r') s++; return s; }
static bool svg_num(const char **ps, double *v) {
    const char *s = svg_ws(*ps); char *e;
    if (!(*s == '-' || *s == '+' || *s == '.' || (*s >= '0' && *s <= '9'))) return false;
    *v = strtod(s, &e);
    if (e == s) return false;
    *ps = e; return true;
}
static bool svg_flag(const char **ps, double *v) {
    const char *s = svg_ws(*ps);
    if (*s != '0' && *s != '1') return false;
    *v = *s - '0'; *ps = s + 1; return true;
}

static void svg_arc(Path *p, double x0, double y0, double rx, double ry, double phi_deg, int fa, int fs, double x, double y) {
    if (x0 == x && y0 == y) return;
    rx = fabs(rx); ry = fabs(ry);
    if (rx == 0 || ry == 0) { path_line_to(p, x, y); return; }
    double phi = phi_deg * M_PI_D / 180.0, cp = cos(phi), sp = sin(phi);
    double dx = (x0 - x) / 2, dy = (y0 - y) / 2;
    double x1p = cp * dx + sp * dy, y1p = -sp * dx + cp * dy;
    double lam = x1p * x1p / (rx * rx) + y1p * y1p / (ry * ry);
    if (lam > 1) { double s = sqrt(lam); rx *= s; ry *= s; }
    double num = rx * rx * ry * ry - rx * rx * y1p * y1p - ry * ry * x1p * x1p;
    double den = rx * rx * y1p * y1p + ry * ry * x1p * x1p;
    double co = den == 0 ? 0 : sqrt(fmax(0, num / den));
    if (fa == fs) co = -co;
    double cxp = co * rx * y1p / ry, cyp = -co * ry * x1p / rx;
    double cx = cp * cxp - sp * cyp + (x0 + x) / 2, cy = sp * cxp + cp * cyp + (y0 + y) / 2;
    double th1 = atan2((y1p - cyp) / ry, (x1p - cxp) / rx);
    double th2 = atan2((-y1p - cyp) / ry, (-x1p - cxp) / rx);
    double dth = th2 - th1;
    if (!fs && dth > 0) dth -= 2 * M_PI_D; else if (fs && dth < 0) dth += 2 * M_PI_D;
    Mat m = { cp * rx, sp * rx, -sp * ry, cp * ry, cx, cy };
    int n = (int)ceil(fabs(dth) / (M_PI_D / 2) - 1e-9); if (n < 1) n = 1;
    for (int i = 0; i < n; i++) unit_arc_seg(p, th1 + dth * i / n, th1 + dth * (i + 1) / n, &m);
}

bool path_from_svg(Path *p, const char *d) {
    const char *s = d; char cmd = 0;
    double cx = 0, cy = 0, sx = 0, sy = 0, lcx = 0, lcy = 0; char prev = 0;
    for (;;) {
        s = svg_ws(s);
        if (!*s) break;
        if ((*s >= 'a' && *s <= 'z') || (*s >= 'A' && *s <= 'Z')) cmd = *s++;
        else if (!cmd) return false;
        else if (cmd == 'M') cmd = 'L'; else if (cmd == 'm') cmd = 'l';
        double v[7]; bool rel = cmd >= 'a'; char C = (char)(rel ? cmd - 32 : cmd);
        double ox = rel ? cx : 0, oy = rel ? cy : 0;
        switch (C) {
        case 'Z': path_close(p); cx = sx; cy = sy; prev = 'Z'; continue;
        case 'M': if (!svg_num(&s, &v[0]) || !svg_num(&s, &v[1])) return false;
            cx = ox + v[0]; cy = oy + v[1]; sx = cx; sy = cy; path_move_to(p, cx, cy); break;
        case 'L': if (!svg_num(&s, &v[0]) || !svg_num(&s, &v[1])) return false;
            cx = ox + v[0]; cy = oy + v[1]; path_line_to(p, cx, cy); break;
        case 'H': if (!svg_num(&s, &v[0])) return false; cx = ox + v[0]; path_line_to(p, cx, cy); break;
        case 'V': if (!svg_num(&s, &v[0])) return false; cy = (rel ? cy : 0) + v[0]; path_line_to(p, cx, cy); break;
        case 'C': for (int i = 0; i < 6; i++) if (!svg_num(&s, &v[i])) return false;
            path_cubic_to(p, ox + v[0], oy + v[1], ox + v[2], oy + v[3], ox + v[4], oy + v[5]);
            lcx = ox + v[2]; lcy = oy + v[3]; cx = ox + v[4]; cy = oy + v[5]; break;
        case 'S': for (int i = 0; i < 4; i++) if (!svg_num(&s, &v[i])) return false;
            { double c1x = (prev == 'C' || prev == 'S') ? 2 * cx - lcx : cx, c1y = (prev == 'C' || prev == 'S') ? 2 * cy - lcy : cy;
              path_cubic_to(p, c1x, c1y, ox + v[0], oy + v[1], ox + v[2], oy + v[3]);
              lcx = ox + v[0]; lcy = oy + v[1]; cx = ox + v[2]; cy = oy + v[3]; } break;
        case 'Q': for (int i = 0; i < 4; i++) if (!svg_num(&s, &v[i])) return false;
            path_quad_to(p, ox + v[0], oy + v[1], ox + v[2], oy + v[3]);
            lcx = ox + v[0]; lcy = oy + v[1]; cx = ox + v[2]; cy = oy + v[3]; break;
        case 'T': for (int i = 0; i < 2; i++) if (!svg_num(&s, &v[i])) return false;
            { double qx = (prev == 'Q' || prev == 'T') ? 2 * cx - lcx : cx, qy = (prev == 'Q' || prev == 'T') ? 2 * cy - lcy : cy;
              path_quad_to(p, qx, qy, ox + v[0], oy + v[1]); lcx = qx; lcy = qy; cx = ox + v[0]; cy = oy + v[1]; } break;
        case 'A': if (!svg_num(&s, &v[0]) || !svg_num(&s, &v[1]) || !svg_num(&s, &v[2]) || !svg_flag(&s, &v[3]) || !svg_flag(&s, &v[4]) ||
                      !svg_num(&s, &v[5]) || !svg_num(&s, &v[6])) return false;
            svg_arc(p, cx, cy, v[0], v[1], v[2], (int)v[3], (int)v[4], ox + v[5], oy + v[6]);
            cx = ox + v[5]; cy = oy + v[6]; break;
        default: return false;
        }
        prev = C;
    }
    return true;
}
