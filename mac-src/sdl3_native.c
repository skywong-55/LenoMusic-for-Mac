/* sdl3_native.c -- Mac reimplementation of LenoSDL3 CPU-side helper layer.
 * Interface: build/leno_module/LenoSDL3/lib/sdl3_native.leno
 * Semantics follow the reference implementations kept in
 * test/bench_native_rr.leno and test/bench_native_verts.leno,
 * plus the boundary assertions in test/test_sdl3_native.leno.
 * Vertex: 8 f32 (x,y,r,g,b,a,u,v). Pixel: u32 RGBA8888 (r<<24|g<<16|b<<8|a).
 */
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>

int l3_version(void) { return 1; }

static float clampf(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}
static int roundi(double v) { return (int)floor(v + 0.5); }

typedef struct { float x, y, r, g, b, a, u, v; } Vert;
static void set_vert(Vert *v, double x, double y, double r, double g,
                     double b, double a, double u, double vv) {
    v->x = (float)x; v->y = (float)y; v->r = (float)r; v->g = (float)g;
    v->b = (float)b; v->a = (float)a; v->u = (float)u; v->v = (float)vv;
}

/* ================= rounded-rect mask ================= */
int l3_rr_mask_size(int M, int lw) {
    int pad = lw > 0 ? 1 : 0;
    return 2 * M + 2 + 2 * pad;
}

void l3_rr_mask(uint32_t *out, int M, int lw) {
    if (!out || M < 0) return;
    int pad = lw > 0 ? 1 : 0;
    int N = 2 * M + 2 + 2 * pad;
    uint32_t bg = (255u << 24) | (255u << 16) | (255u << 8);
    for (int i = 0; i < N * N; i++) out[i] = bg;
    int half = N / 2;
    double c = M + 1 + pad;
    double fM = M, fLw = lw;
    double o2 = (fM + 0.5) * (fM + 0.5);
    double i2 = (fM - 0.5) * (fM - 0.5);
    double kFull = (fM - fLw + 0.5) * (fM - fLw + 0.5);
    double kHole = (fM - fLw - 0.5) * (fM - fLw - 0.5);
    for (int py = 0; py < half; py++) {
        double dy = fabs(py + 0.5 - c);
        double qy = dy - 1.0; if (qy < 0) qy = 0;
        double qy2 = qy * qy;
        int my = N - 1 - py;
        for (int px = 0; px < half; px++) {
            double dx = fabs(px + 0.5 - c);
            double qx = dx - 1.0; if (qx < 0) qx = 0;
            double dd2 = qx * qx + qy2;
            if (dd2 >= o2) continue;
            int full = dd2 <= i2;
            if (lw > 0) {
                if (dd2 <= kHole) continue;
                if (dd2 < kFull) full = 0;
            }
            int a = 255;
            if (!full) {
                double dd = sqrt(dd2);
                double cov = clampf((float)(0.5 - (dd - fM)), 0, 1);
                if (lw > 0) {
                    double ci = clampf((float)(0.5 + (dd - (fM - fLw))), 0, 1);
                    cov = cov * ci;
                }
                a = roundi(cov * 255.0);
            }
            uint32_t col = bg | (uint32_t)a;
            int mx = N - 1 - px;
            out[py * N + px] = col;
            out[py * N + mx] = col;
            out[my * N + px] = col;
            out[my * N + mx] = col;
        }
    }
}

/* ================= AA line profile texture ================= */
void l3_line_tex(uint32_t *out, int W, int H) {
    if (!out || W <= 0 || H <= 0) return;
    for (int yy = 0; yy < H; yy++)
        for (int xx = 0; xx < W; xx++) {
            double d = fabs(((xx + 0.5) / W - 0.5) * 2.0);
            double cov = 1.0 - d;
            if (cov < 0) cov = 0;
            out[yy * W + xx] = (255u << 24) | (255u << 16) | (255u << 8) |
                               (uint32_t)roundi(cov * 255.0);
        }
}

/* ================= pixel buffer ops ================= */
static uint32_t pack_rgba(int r, int g, int b, int a) {
    return ((uint32_t)(r & 255) << 24) | ((uint32_t)(g & 255) << 16) |
           ((uint32_t)(b & 255) << 8) | (uint32_t)(a & 255);
}
void l3_pixel_fill(uint32_t *p, int w, int h, int r, int g, int b, int a) {
    if (!p || w <= 0 || h <= 0) return;
    uint32_t col = pack_rgba(r, g, b, a);
    for (int i = 0; i < w * h; i++) p[i] = col;
}
void l3_pixel_fill_span(uint32_t *p, int w, int h, int x, int y, int len,
                        int r, int g, int b, int a) {
    if (!p || len <= 0 || y < 0 || y >= h) return;
    int x1 = x + len;
    if (x < 0) x = 0;
    if (x1 > w) x1 = w;
    uint32_t col = pack_rgba(r, g, b, a);
    for (int i = x; i < x1; i++) p[y * w + i] = col;
}
void l3_pixel_fill_rect(uint32_t *p, int w, int h, int x, int y, int bw, int bh,
                        int r, int g, int b, int a) {
    if (!p || bw <= 0 || bh <= 0) return;
    int x0 = x < 0 ? 0 : x;
    int x1 = x + bw; if (x1 > w) x1 = w;
    int y0 = y < 0 ? 0 : y;
    int y1 = y + bh; if (y1 > h) y1 = h;
    if (x1 <= x0 || y1 <= y0) return;
    uint32_t col = pack_rgba(r, g, b, a);
    for (int yy = y0; yy < y1; yy++)
        for (int xx = x0; xx < x1; xx++) p[yy * w + xx] = col;
}

/* ================= AA line vertices ================= */
int l3_push_aa_line(Vert *buf, int vn, double x1, double y1, double x2, double y2,
                    double cr, double cg, double cb, double ca) {
    if (!buf) return vn;
    double dx = x2 - x1, dy = y2 - y1;
    double len = sqrt(dx * dx + dy * dy);
    if (len <= 0.0001) return vn;
    double nx = -dy / len, ny = dx / len;
    double px[6] = {x1 + nx, x2 + nx, x2 - nx, x1 + nx, x2 - nx, x1 - nx};
    double py[6] = {y1 + ny, y2 + ny, y2 - ny, y1 + ny, y2 - ny, y1 - ny};
    double uu[6] = {0, 0, 1, 0, 1, 1};
    for (int k = 0; k < 6; k++)
        set_vert(&buf[vn + k], px[k], py[k], cr, cg, cb, ca, uu[k], 0.25);
    return vn + 6;
}

int l3_edge_aa(Vert *buf, int vn, const double *p, int segs) {
    if (!buf || !p || segs <= 0) return vn;
    double x1 = p[0], y1 = p[1], x2 = p[2], y2 = p[3];
    double r1 = p[4], g1 = p[5], b1 = p[6], a1 = p[7];
    double r2 = p[8], g2 = p[9], b2 = p[10], a2 = p[11];
    double dx = (x2 - x1) / segs, dy = (y2 - y1) / segs;
    double dr = (r2 - r1) / segs, dg = (g2 - g1) / segs;
    double db = (b2 - b1) / segs, da = (a2 - a1) / segs;
    for (int i = 0; i < segs; i++) {
        double t0 = i, t1 = i + 1;
        double mr = r1 + dr * (t0 + t1) * 0.5;
        double mg = g1 + dg * (t0 + t1) * 0.5;
        double mb = b1 + db * (t0 + t1) * 0.5;
        double ma = a1 + da * (t0 + t1) * 0.5;
        vn = l3_push_aa_line(buf, vn, x1 + dx * t0, y1 + dy * t0,
                             x1 + dx * t1, y1 + dy * t1, mr, mg, mb, ma);
    }
    return vn;
}

int l3_aa_lines_run(Vert *out, const float *lines, int start, int count,
                    double cr, double cg, double cb, double ca) {
    if (!out || !lines) return 0;
    int got = 0, vn = 0;
    for (int i = start; i < count; i++) {
        double x1 = lines[i * 4], y1 = lines[i * 4 + 1];
        double x2 = lines[i * 4 + 2], y2 = lines[i * 4 + 3];
        if (fabs(y2 - y1) < 0.01 || fabs(x2 - x1) < 0.01) break;
        vn = l3_push_aa_line(out, vn, x1, y1, x2, y2, cr, cg, cb, ca);
        got++;
    }
    return got;
}

/* ================= pie ================= */
static int pie_segs_calc(double span) {
    int segs = (int)(span / 6.0);
    if (segs < 6) segs = 6;
    if (segs > 120) segs = 120;
    return segs;
}
int l3_pie_segs(double a0, double a1) {
    double span = a1 - a0;
    if (span <= 0) return 0;
    if (span >= 360.0) span = 359.999;
    return pie_segs_calc(span);
}
int l3_pie_body(Vert *out, double cx, double cy, double r, double a0, double a1,
                int cr, int cg, int cb, int ca, int soft) {
    if (!out) return 0;
    double span = a1 - a0;
    if (span >= 360.0) span = 359.999;
    if (span <= 0) return 0;
    double fr = cr / 255.0, fg = cg / 255.0, fb = cb / 255.0, fa = ca / 255.0;
    double rf = soft ? r - 0.5 : r;
    int segs = pie_segs_calc(span);
    double d2r = 3.14159265 / 180.0;
    for (int i = 0; i < segs; i++) {
        double p1 = a0 + span * i / segs;
        double p2 = a0 + span * (i + 1) / segs;
        set_vert(&out[i * 3], cx, cy, fr, fg, fb, fa, 0, 0);
        set_vert(&out[i * 3 + 1], cx + rf * cos(p1 * d2r), cy + rf * sin(p1 * d2r),
                 fr, fg, fb, fa, 0, 0);
        set_vert(&out[i * 3 + 2], cx + rf * cos(p2 * d2r), cy + rf * sin(p2 * d2r),
                 fr, fg, fb, fa, 0, 0);
    }
    return segs * 3;
}
int l3_pie_rim(Vert *out, double cx, double cy, double r, double a0, double a1,
               int cr, int cg, int cb, int ca, int soft) {
    if (!out || !soft) return 0;
    double span = a1 - a0;
    if (span >= 360.0) span = 359.999;
    if (span <= 0) return 0;
    double fr = cr / 255.0, fg = cg / 255.0, fb = cb / 255.0, fa = ca / 255.0;
    double rf = r - 0.5;
    int segs = pie_segs_calc(span);
    double d2r = 3.14159265 / 180.0;
    int vn = 0;
    for (int i = 0; i < segs; i++) {
        double p1 = a0 + span * i / segs;
        double p2 = a0 + span * (i + 1) / segs;
        vn = l3_push_aa_line(out, vn,
            cx + rf * cos(p1 * d2r), cy + rf * sin(p1 * d2r),
            cx + rf * cos(p2 * d2r), cy + rf * sin(p2 * d2r), fr, fg, fb, fa);
    }
    vn = l3_push_aa_line(out, vn, cx, cy,
        cx + rf * cos(a0 * d2r), cy + rf * sin(a0 * d2r), fr, fg, fb, fa);
    return vn;
}

/* ================= nine-slice mask verts ================= */
int l3_mask9_verts(Vert *out, int M, double x, double y, double w, double h,
                   double r, double corner,
                   double cr, double cg, double cb, double ca) {
    if (!out) return 0;
    int N = 2 * M + 2;
    double inv = 1.0 / N;
    double ox = x + r - corner, oy = y + r - corner;
    double midW = w - 2.0 * r, midH = h - 2.0 * r;
    int vn = 0;
    for (int cc = 0; cc < 3; cc++) {
        double sx = 0, sw2 = M;
        if (cc == 1) { sx = M; sw2 = 2.0; }
        if (cc == 2) { sx = M + 2; }
        double dx = ox, dw2 = corner;
        if (cc == 1) { dx = x + r; dw2 = midW; }
        if (cc == 2) { dx = x + w - r; }
        for (int rr = 0; rr < 3; rr++) {
            double sy = 0, sh2 = M;
            if (rr == 1) { sy = M; sh2 = 2.0; }
            if (rr == 2) { sy = M + 2; }
            double dy = oy, dh2 = corner;
            if (rr == 1) { dy = y + r; dh2 = midH; }
            if (rr == 2) { dy = y + h - r; }
            if (dw2 <= 0) dw2 = 0;
            if (dh2 <= 0) dh2 = 0;
            double u0 = sx * inv, u1 = (sx + sw2) * inv;
            double v0 = sy * inv, v1 = (sy + sh2) * inv;
            set_vert(&out[vn],     dx,       dy,       cr, cg, cb, ca, u0, v0);
            set_vert(&out[vn + 1], dx + dw2, dy,       cr, cg, cb, ca, u1, v0);
            set_vert(&out[vn + 2], dx + dw2, dy + dh2, cr, cg, cb, ca, u1, v1);
            set_vert(&out[vn + 3], dx,       dy + dh2, cr, cg, cb, ca, u0, v1);
            vn += 4;
        }
    }
    return vn;
}

/* ================= text batch ================= */
void l3_tex_batch_verts(Vert *verts, int32_t *idx, const float *entries, int count) {
    if (!verts || !idx || !entries) return;
    for (int k = 0; k < count; k++) {
        const float *e = entries + k * 9;
        double dx = e[0], dy = e[1], dw = e[2], dh = e[3], alpha = e[4];
        double eu0 = e[5], ev0 = e[6], eu1 = e[7], ev1 = e[8];
        int vi = k * 4;
        set_vert(&verts[vi],     dx,      dy,      1, 1, 1, alpha, eu0, ev0);
        set_vert(&verts[vi + 1], dx + dw, dy,      1, 1, 1, alpha, eu1, ev0);
        set_vert(&verts[vi + 2], dx + dw, dy + dh, 1, 1, 1, alpha, eu1, ev1);
        set_vert(&verts[vi + 3], dx,      dy + dh, 1, 1, 1, alpha, eu0, ev1);
        int32_t *io = idx + k * 6;
        io[0] = vi; io[1] = vi + 1; io[2] = vi + 2;
        io[3] = vi; io[4] = vi + 2; io[5] = vi + 3;
    }
}

/* ================= gradients ================= */
/* packed color here is AARRGGBB (theme Color), per bench reference */
static uint32_t mix_color(uint32_t a, uint32_t b, double t) {
    t = clampf((float)t, 0, 1);
    int ar = (a >> 16) & 255, ag = (a >> 8) & 255, ab = a & 255, aa = (a >> 24) & 255;
    int br = (b >> 16) & 255, bg = (b >> 8) & 255, bb = b & 255, ba = (b >> 24) & 255;
    int rr = (int)(ar + (br - ar) * t);
    int gg = (int)(ag + (bg - ag) * t);
    int bl = (int)(ab + (bb - ab) * t);
    int al = (int)(aa + (ba - aa) * t);
    return ((uint32_t)al << 24) | ((uint32_t)rr << 16) | ((uint32_t)gg << 8) | (uint32_t)bl;
}
static void rgba_f(uint32_t c, double alpha_scale, double out[4]) {
    int aa = (c >> 24) & 255, rr = (c >> 16) & 255;
    int gg = (c >> 8) & 255, bb = c & 255;
    if (alpha_scale < 1.0) aa = (int)(aa * alpha_scale);
    out[0] = rr / 255.0; out[1] = gg / 255.0;
    out[2] = bb / 255.0; out[3] = aa / 255.0;
}
static void grad_quad(Vert *v, double x, double y, double x2, double y2,
                      const double c1[4], const double c2[4], int dir) {
    double xs[6] = {x, x2, x2, x, x2, x};
    double ys[6] = {y, y, y2, y, y2, y2};
    /* dir 0 vertical: top verts c1, bottom c2. dir 1 horizontal: left c1, right c2 */
    int pick[6];
    if (dir == 1) { int p[6] = {0, 1, 1, 0, 1, 0}; memcpy(pick, p, sizeof(p)); }
    else          { int p[6] = {0, 0, 1, 0, 1, 1}; memcpy(pick, p, sizeof(p)); }
    for (int k = 0; k < 6; k++) {
        const double *c = pick[k] ? c2 : c1;
        set_vert(&v[k], xs[k], ys[k], c[0], c[1], c[2], c[3], 0, 0);
    }
}
void l3_grad_rect_verts(Vert *out, double x, double y, double w, double h,
                        uint32_t c1, uint32_t c2, int dir, double alpha_scale) {
    if (!out) return;
    double a[4], b[4];
    rgba_f(c1, alpha_scale, a);
    rgba_f(c2, alpha_scale, b);
    grad_quad(out, x, y, x + w, y + h, a, b, dir);
}

int l3_grad_rounded_quads(Vert *out, int max_quads, double x, double y,
                          double w, double h, double rad,
                          uint32_t c1, uint32_t c2, int dir, double alpha_scale) {
    if (!out || w <= 0 || h <= 0) return 0;
    if (rad > w * 0.5) rad = w * 0.5;
    if (rad > h * 0.5) rad = h * 0.5;
    double step = h > 200.0 ? 2.0 : 1.0;
    /* first pass: count rows that produce quads */
    int need = 0;
    for (double yy = y; yy < y + h; yy += step) {
        double hh = step;
        if (yy + hh > y + h) hh = y + h - yy;
        double inset = 0, mid = yy + hh * 0.5;
        if (mid < y + rad) {
            double d = (y + rad) - mid;
            double q = rad * rad - d * d; if (q < 0) q = 0;
            inset = rad - sqrt(q);
        } else if (mid > y + h - rad) {
            double d = mid - (y + h - rad);
            double q = rad * rad - d * d; if (q < 0) q = 0;
            inset = rad - sqrt(q);
        }
        if (inset < 0) inset = 0;
        if (w - 2.0 * inset > 0.5) need++;
    }
    if (need > max_quads) return -1;
    int qn = 0;
    for (double yy = y; yy < y + h; yy += step) {
        double hh = step;
        if (yy + hh > y + h) hh = y + h - yy;
        double inset = 0, mid = yy + hh * 0.5;
        if (mid < y + rad) {
            double d = (y + rad) - mid;
            double q = rad * rad - d * d; if (q < 0) q = 0;
            inset = rad - sqrt(q);
        } else if (mid > y + h - rad) {
            double d = mid - (y + h - rad);
            double q = rad * rad - d * d; if (q < 0) q = 0;
            inset = rad - sqrt(q);
        }
        if (inset < 0) inset = 0;
        double rx = x + inset, rw = w - 2.0 * inset;
        if (rw <= 0.5) continue;
        uint32_t mc1, mc2;
        if (dir == 1) {
            mc1 = mix_color(c1, c2, (rx - x) / w);
            mc2 = mix_color(c1, c2, (rx + rw - x) / w);
        } else {
            double t0 = (yy - y) / h;
            double t1 = (yy + hh - y) / h;
            if (t1 > 1.0) t1 = 1.0;
            mc1 = mix_color(c1, c2, t0);
            mc2 = mix_color(c1, c2, t1);
        }
        double a[4], b[4];
        rgba_f(mc1, alpha_scale, a);
        rgba_f(mc2, alpha_scale, b);
        grad_quad(&out[qn * 6], rx, yy, rx + rw, yy + hh, a, b, dir);
        qn++;
    }
    return qn;
}

/* ================= triangle fill ================= */
int l3_tri_fill(Vert *body, Vert *rim, const double *p, int blend_ok, int grad,
                int32_t *rim_count_out) {
    if (rim_count_out) *rim_count_out = 0;
    if (!body || !p) return 0;
    double x[3] = {p[0], p[2], p[4]};
    double y[3] = {p[1], p[3], p[5]};
    double col[3][4];
    for (int i = 0; i < 3; i++)
        for (int c = 0; c < 4; c++) col[i][c] = p[6 + i * 4 + c];
    double a = hypot(x[1] - x[2], y[1] - y[2]);
    double b = hypot(x[0] - x[2], y[0] - y[2]);
    double cc = hypot(x[0] - x[1], y[0] - y[1]);
    double per = a + b + cc;
    double area2 = fabs((x[1] - x[0]) * (y[2] - y[0]) -
                        (x[2] - x[0]) * (y[1] - y[0]));
    if (per <= 0 || area2 <= 0) return 0;
    double rin = area2 / per; /* 2*area/perimeter */
    double ix = (a * x[0] + b * x[1] + cc * x[2]) / per;
    double iy = (a * y[0] + b * y[1] + cc * y[2]) / per;
    int soft = blend_ok && rin > 0.75;
    double sx[3], sy[3];
    for (int i = 0; i < 3; i++) {
        if (soft) {
            double k = (rin - 0.5) / rin;
            sx[i] = ix + (x[i] - ix) * k;
            sy[i] = iy + (y[i] - iy) * k;
        } else { sx[i] = x[i]; sy[i] = y[i]; }
        set_vert(&body[i], sx[i], sy[i], col[i][0], col[i][1], col[i][2], col[i][3], 0, 0);
    }
    if (!soft || !rim) return 3;
    int segs = 1;
    if (grad) {
        double maxlen = a > b ? (a > cc ? a : cc) : (b > cc ? b : cc);
        segs = (int)(maxlen / 6.0);
        if (segs < 1) segs = 1;
        if (segs > 24) segs = 24;
    }
    int vn = 0;
    for (int e = 0; e < 3; e++) {
        int i0 = e, i1 = (e + 1) % 3;
        double pp[12] = {sx[i0], sy[i0], sx[i1], sy[i1],
                         col[i0][0], col[i0][1], col[i0][2], col[i0][3],
                         col[i1][0], col[i1][1], col[i1][2], col[i1][3]};
        vn = l3_edge_aa(rim, vn, pp, segs);
    }
    if (rim_count_out) *rim_count_out = vn;
    return 3;
}

/* ================= clip ================= */
int l3_clip_intersect(const int32_t *cur, const int32_t *rect, int32_t *out) {
    if (!cur || !rect || !out) return 0;
    int x0 = cur[0] > rect[0] ? cur[0] : rect[0];
    int y0 = cur[1] > rect[1] ? cur[1] : rect[1];
    int x1 = cur[0] + cur[2] < rect[0] + rect[2] ? cur[0] + cur[2] : rect[0] + rect[2];
    int y1 = cur[1] + cur[3] < rect[1] + rect[3] ? cur[1] + cur[3] : rect[1] + rect[3];
    int w = x1 - x0; if (w < 0) w = 0;
    int h = y1 - y0; if (h < 0) h = 0;
    out[0] = x0; out[1] = y0; out[2] = w; out[3] = h;
    return (x0 == cur[0] && y0 == cur[1] && w == cur[2] && h == cur[3]) ? 0 : 1;
}

/* ================= rounded-rect fallback geometry ================= */
static int corner_segs(double r) {
    int s = roundi(5.0 * sqrt(r > 0 ? r : 0));
    if (s < 8) s = 8;
    if (s > 48) s = 48;
    return s;
}
int l3_rr_fan_verts(Vert *out, double x, double y, double w, double h, double r,
                    double cr, double cg, double cb, double ca) {
    if (!out) return 0;
    if (r > w * 0.5) r = w * 0.5;
    if (r > h * 0.5) r = h * 0.5;
    int segs = corner_segs(r);
    double fr = r + 0.5;
    double cx[4] = {x + r, x + w - r, x + w - r, x + r};
    double cy[4] = {y + r, y + r, y + h - r, y + h - r};
    double a_start[4] = {M_PI, 1.5 * M_PI, 0.0, 0.5 * M_PI};
    int vn = 0;
    for (int c = 0; c < 4; c++) {
        for (int i = 0; i < segs; i++) {
            double a0 = a_start[c] + (M_PI / 2) * i / segs;
            double a1 = a_start[c] + (M_PI / 2) * (i + 1) / segs;
            set_vert(&out[vn++], cx[c], cy[c], cr, cg, cb, ca, 0, 0);
            set_vert(&out[vn++], cx[c] + fr * cos(a0), cy[c] + fr * sin(a0),
                     cr, cg, cb, ca, 0, 0);
            set_vert(&out[vn++], cx[c] + fr * cos(a1), cy[c] + fr * sin(a1),
                     cr, cg, cb, ca, 0, 0);
        }
    }
    return vn;
}
int l3_rr_ring_pts(float *out, double x, double y, double w, double h, double r) {
    if (!out) return 0;
    if (r > w * 0.5) r = w * 0.5;
    if (r > h * 0.5) r = h * 0.5;
    int segs = corner_segs(r);
    double cx[4] = {x + r, x + w - r, x + w - r, x + r};
    double cy[4] = {y + r, y + r, y + h - r, y + h - r};
    double a_start[4] = {M_PI, 1.5 * M_PI, 0.0, 0.5 * M_PI};
    int n = 0;
    for (int c = 0; c < 4; c++) {
        for (int i = 0; i <= segs; i++) {
            double a = a_start[c] + (M_PI / 2) * i / segs;
            out[n * 2] = (float)(cx[c] + r * cos(a));
            out[n * 2 + 1] = (float)(cy[c] + r * sin(a));
            n++;
        }
    }
    out[n * 2] = out[0];
    out[n * 2 + 1] = out[1];
    n++;
    return n;
}

/* ================= text tools ================= */
int l3_leading_ws(const char *s, int n) {
    if (!s) return 0;
    int i = 0;
    while (i < n && (s[i] == ' ' || s[i] == '\t')) i++;
    return i;
}

typedef struct { int32_t cp; double w; int used; } CpwEntry;
typedef struct { CpwEntry *e; int cap, count; } Cpw;
void *l3_cpw_new(void) {
    Cpw *t = (Cpw *)calloc(1, sizeof(Cpw));
    if (!t) return NULL;
    t->cap = 256;
    t->e = (CpwEntry *)calloc(t->cap, sizeof(CpwEntry));
    if (!t->e) { free(t); return NULL; }
    return t;
}
void l3_cpw_free(void *tv) {
    Cpw *t = (Cpw *)tv;
    if (!t) return;
    free(t->e);
    free(t);
}
static CpwEntry *cpw_slot(Cpw *t, int32_t cp, int create) {
    if (!t || !t->e) return NULL;
    if (create && t->count * 2 >= t->cap) {
        int ncap = t->cap * 2;
        CpwEntry *ne = (CpwEntry *)calloc(ncap, sizeof(CpwEntry));
        if (!ne) return NULL;
        for (int i = 0; i < t->cap; i++) if (t->e[i].used) {
            int j = (int)((uint32_t)t->e[i].cp * 2654435761u) & (ncap - 1);
            while (ne[j].used) j = (j + 1) & (ncap - 1);
            ne[j] = t->e[i];
        }
        free(t->e); t->e = ne; t->cap = ncap;
    }
    int j = (int)((uint32_t)cp * 2654435761u) & (t->cap - 1);
    while (t->e[j].used && t->e[j].cp != cp) j = (j + 1) & (t->cap - 1);
    if (!t->e[j].used && create) {
        t->e[j].used = 1; t->e[j].cp = cp; t->e[j].w = -1;
        t->count++;
    }
    return &t->e[j];
}
double l3_cpw_get(void *tv, int32_t cp) {
    CpwEntry *e = cpw_slot((Cpw *)tv, cp, 0);
    return (e && e->used) ? e->w : -1.0;
}
void l3_cpw_set(void *tv, int32_t cp, double w) {
    CpwEntry *e = cpw_slot((Cpw *)tv, cp, 1);
    if (e) e->w = w;
}

/* decode one UTF-8 codepoint; return byte length or -1 */
static int utf8_decode(const unsigned char *s, int n, int32_t *cp) {
    if (n <= 0) return -1;
    unsigned char c = s[0];
    if (c < 0x80) { *cp = c; return 1; }
    if ((c & 0xE0) == 0xC0 && n >= 2 && (s[1] & 0xC0) == 0x80) {
        *cp = ((c & 0x1F) << 6) | (s[1] & 0x3F);
        return *cp >= 0x80 ? 2 : -1;
    }
    if ((c & 0xF0) == 0xE0 && n >= 3 && (s[1] & 0xC0) == 0x80 && (s[2] & 0xC0) == 0x80) {
        *cp = ((c & 0x0F) << 12) | ((s[1] & 0x3F) << 6) | (s[2] & 0x3F);
        return *cp >= 0x800 ? 3 : -1;
    }
    if ((c & 0xF8) == 0xF0 && n >= 4 && (s[1] & 0xC0) == 0x80 &&
        (s[2] & 0xC0) == 0x80 && (s[3] & 0xC0) == 0x80) {
        *cp = ((c & 0x07) << 18) | ((s[1] & 0x3F) << 12) |
              ((s[2] & 0x3F) << 6) | (s[3] & 0x3F);
        return (*cp >= 0x10000 && *cp <= 0x10FFFF) ? 4 : -1;
    }
    return -1;
}

int l3_wrap_line(const char *s, int n, const double *ascii_w, void *cpw,
                 double max_w, int32_t *out_breaks, int out_cap) {
    if (!s || n < 0 || !ascii_w || !out_breaks) return -1;
    int segs = 0;
    int pos = 0;          /* byte offset */
    int char_idx = 0;     /* chars consumed */
    double line_w = 0;
    int line_chars = 0;
    while (pos < n) {
        int32_t cp;
        int bl = utf8_decode((const unsigned char *)s + pos, n - pos, &cp);
        if (bl < 0) return -1;
        double cw;
        if (cp < 128) {
            cw = ascii_w[cp];
            if (cw < 0) return -(cp + 3);
        } else {
            cw = l3_cpw_get(cpw, cp);
            if (cw < 0) return -(cp + 1000);
        }
        if (line_chars > 0 && line_w + cw > max_w) {
            if (segs >= out_cap) return -2;
            out_breaks[segs++] = char_idx;
            line_w = 0;
            line_chars = 0;
        }
        line_w += cw;
        line_chars++;
        char_idx++;
        pos += bl;
    }
    if (line_chars > 0 || segs == 0) {
        if (segs >= out_cap) return -2;
        out_breaks[segs++] = char_idx;
    }
    return segs;
}

#include <dlfcn.h>
typedef void* (*l3_openfont_fn)(const char*, float);
void* l3_font_open(const char* path, int ptsize) {
    static l3_openfont_fn fn = 0;
    if (!fn) {
        void* h = dlopen("SDL3_ttf.dylib", RTLD_NOW);
        if (!h) h = dlopen("mac/SDL3_ttf.dylib", RTLD_NOW);
        if (!h) return 0;
        fn = (l3_openfont_fn)dlsym(h, "TTF_OpenFont");
        if (!fn) return 0;
    }
    return fn(path, (float)ptsize);
}


int l3_mask9_packed(Vert* out, int M, double* p){return l3_mask9_verts(out,M,p[0],p[1],p[2],p[3],p[4],p[5],p[6],p[7],p[8],p[9]);}
int l3_grad_packed(Vert* out, int q, double* p, unsigned c1, unsigned c2, int d){return l3_grad_rounded_quads(out,q,p[0],p[1],p[2],p[3],p[4],c1,c2,d,p[5]);}
int l3_push_packed(Vert* buf, int vn, double* p){return l3_push_aa_line(buf,vn,p[0],p[1],p[2],p[3],p[4],p[5],p[6],p[7]);}
typedef int (*l3_line_fn)(void*, float, float, float, float);
int l3_render_line(void* r, int x1, int y1, int x2, int y2){
  static l3_line_fn fn=0;
  if(!fn){ void* h=dlopen("SDL3.dylib",RTLD_NOW); if(!h) h=dlopen("mac/SDL3.dylib",RTLD_NOW); if(!h) return 0; fn=(l3_line_fn)dlsym(h,"SDL_RenderLine"); if(!fn) return 0; }
  return fn(r,(float)x1,(float)y1,(float)x2,(float)y2);
}

int l3_aa_packed(Vert* out, float* lines, int start, int count, double* p){return l3_aa_lines_run(out,lines,start,count,p[0],p[1],p[2],p[3]);}
int l3_pie_body_packed(Vert* out, double* p, int cr,int cg,int cb,int ca,int soft){return l3_pie_body(out,p[0],p[1],p[2],p[3],p[4],cr,cg,cb,ca,soft);}
int l3_pie_rim_packed(Vert* out, double* p, int cr,int cg,int cb,int ca,int soft){return l3_pie_rim(out,p[0],p[1],p[2],p[3],p[4],cr,cg,cb,ca,soft);}
void l3_grad_rect_packed(Vert* out, double* p, unsigned c1, unsigned c2, int dir){l3_grad_rect_verts(out,p[0],p[1],p[2],p[3],c1,c2,dir,p[4]);}
int l3_rr_fan_packed(Vert* out, double* p){return l3_rr_fan_verts(out,p[0],p[1],p[2],p[3],p[4],p[5],p[6],p[7],p[8]);}
int l3_rr_ring_packed(float* out, double* p){return l3_rr_ring_pts(out,p[0],p[1],p[2],p[3],p[4]);}

typedef int (*l3_setopt_fn)(void*, int, ...);
static l3_setopt_fn l3_setopt(void){
    static l3_setopt_fn fn=0;
    if(!fn){ void* h=dlopen("/usr/lib/libcurl.4.dylib",RTLD_NOW); if(!h) h=dlopen("libcurl.4.dylib",RTLD_NOW); if(h) fn=(l3_setopt_fn)dlsym(h,"curl_easy_setopt"); }
    return fn;
}
int l3_curl_setopt_long(void* h,int o,long v){ l3_setopt_fn f=l3_setopt(); return f?f(h,o,v):-1; }
int l3_curl_setopt_str(void* h,int o,const char* v){ if(o==10004) v=""; /* CURLOPT_PROXY */ l3_setopt_fn f=l3_setopt(); return f?f(h,o,v):-1; }
int l3_curl_setopt_ptr(void* h,int o,void* v){ l3_setopt_fn f=l3_setopt(); return f?f(h,o,v):-1; }
int l3_curl_setopt_double(void* h,int o,double v){ l3_setopt_fn f=l3_setopt(); return f?f(h,o,v):-1; }
typedef int (*l3_getinfo_fn)(void*, int, ...);
int l3_curl_getinfo_ptr(void* h,int o,void* v){
    static l3_getinfo_fn fn=0;
    if(!fn){ void* lh=dlopen("/usr/lib/libcurl.4.dylib",RTLD_NOW); if(lh) fn=(l3_getinfo_fn)dlsym(lh,"curl_easy_getinfo"); }
    return fn?fn(h,o,v):-1;
}

#include <dlfcn.h>
typedef void* id; typedef void* SEL;
#include <stdio.h>
static int l3_mac_titlebar_apply(void* sdlwin){
  /* SDL 已被主程序加载：先在全局符号表里找，找不到再按同目录加载 */
  unsigned (*getprops)(void*)=dlsym((void*)-2,"SDL_GetWindowProperties");
  void* (*getptr)(unsigned,const char*,void*)=dlsym((void*)-2,"SDL_GetPointerProperty");
  if(!getprops||!getptr){
    void* sdl=dlopen("@loader_path/SDL3.dylib",1);
    if(!sdl) sdl=dlopen("SDL3.dylib",1);
    if(!sdl) sdl=dlopen("mac/SDL3.dylib",1);
    if(!sdl){ printf("[titlebar] SDL3 load FAIL\n"); fflush(stdout); return 0; }
    getprops=dlsym(sdl,"SDL_GetWindowProperties");
    getptr=dlsym(sdl,"SDL_GetPointerProperty");
  }
  if(!getprops||!getptr) return 0;
  id win=getptr(getprops(sdlwin),"SDL.window.cocoa.window",0);
  if(!win) return 0;
  void* objc=dlopen("/usr/lib/libobjc.A.dylib",1); if(!objc) return 0;
  SEL (*sel)(const char*)=dlsym(objc,"sel_registerName");
  id (*msg)(id,SEL,id)=dlsym(objc,"objc_msgSend");
  if(!sel||!msg) return 0;
  { int (*setmin)(void*,int,int)=dlsym((void*)-2,"SDL_SetWindowMinimumSize");
    int (*getsize)(void*,int*,int*)=dlsym((void*)-2,"SDL_GetWindowSize");
    int ww=0,hh=0; if(getsize) getsize(sdlwin,&ww,&hh);
    if(setmin && (ww>=1000||hh>560)) setmin(sdlwin,1050,620); }
  long mask=(long)msg(win,sel("styleMask"),0);
  /* reapply-guard: fullscreen 中不插手；已是 fullSize 直接返回 */
  if(mask & (1<<14)) return 1;
  /* fullSize 也重套：退出全屏后样式会被刷回 */
  typedef struct { double x,y,w,h; } TbRect;
  void (*stret)(void*,id,SEL)=dlsym(objc,"objc_msgSend_stret");
  static int tb_first = 1;
  TbRect tb_before = {0,0,0,0};
  if(stret) stret(&tb_before,win,sel("frame"));
  mask |= (1<<15); /* fullSizeContentView */
  mask |= (1<<0)|(1<<1)|(1<<2)|(1<<3); /* titled closable miniaturizable resizable */
  { int (*getsize2)(void*,int*,int*)=dlsym((void*)-2,"SDL_GetWindowSize");
    int ww2=0,hh2=0; if(getsize2) getsize2(sdlwin,&ww2,&hh2);
    if(ww2>0 && ww2<1000 && hh2<=560) mask &= ~((1<<2)|(1<<3)); /* 对话框只留关闭钮 */ }
  msg(win,sel("setStyleMask:"),(id)mask);
  { int (*getsize3)(void*,int*,int*)=dlsym((void*)-2,"SDL_GetWindowSize");
    int ww3=0,hh3=0; if(getsize3) getsize3(sdlwin,&ww3,&hh3);
    if(ww3>0 && ww3<1000 && hh3<=560){
      id b1=msg(win,sel("standardWindowButton:"),(id)1);
      id b2=msg(win,sel("standardWindowButton:"),(id)2);
      if(b1) msg(b1,sel("setHidden:"),(id)1);
      if(b2) msg(b2,sel("setHidden:"),(id)1);
    } }
  msg(win,sel("setTitleVisibility:"),(id)1);
  msg(win,sel("makeKeyAndOrderFront:"),0);
  msg(win,sel("setMovable:"),(id)1); /* 拖动/双击交给 SDL 标题栏 */
  msg(win,sel("setTitlebarAppearsTransparent:"),(id)1);
  msg(win,sel("setTitlebarSeparatorStyle:"),(id)0);
  msg(win,sel("setAnimationBehavior:"),(id)2); /* NSWindowAnimationBehaviorNone: 放大/还原不走动画 */
  { void* cls=((id(*)(const char*))dlsym(objc,"objc_getClass"))("NSColor");
    id c=((id(*)(id,SEL,double,double,double,double))msg)(cls,sel("colorWithCalibratedRed:green:blue:alpha:"),0.91,0.91,0.93,1.0);
    msg(win,sel("setBackgroundColor:"),c); }
  /* 全屏退出后重应用会让窗口高度少一个标题栏高，补回来（首次应用不补） */
  if(stret && !tb_first && !(long)msg(win,sel("isZoomed"),0)){
    TbRect tb_after; stret(&tb_after,win,sel("frame"));
    if(tb_after.h < tb_before.h - 1){
      tb_after.y -= (tb_before.h - tb_after.h);
      tb_after.h = tb_before.h;
      ((void(*)(id,SEL,TbRect,long,long))msg)(win,sel("setFrame:display:animate:"),tb_after,1,0);
    }
  }
  tb_first = 0;
  return 1;
}

typedef struct { double x,y,w,h; } L3Rect2;
static L3Rect2 l3_saved_frame; static int l3_has_saved = 0;
int l3_mac_zoom(void* sdlwin){
  unsigned (*getprops)(void*)=dlsym((void*)-2,"SDL_GetWindowProperties");
  void* (*getptr)(unsigned,const char*,void*)=dlsym((void*)-2,"SDL_GetPointerProperty");
  if(!getprops||!getptr) return 0;
  id win=getptr(getprops(sdlwin),"SDL.window.cocoa.window",0);
  if(!win) return 0;
  void* objc=dlopen("/usr/lib/libobjc.A.dylib",1); if(!objc) return 0;
  SEL (*sel)(const char*)=dlsym(objc,"sel_registerName");
  id (*msg)(id,SEL,id)=dlsym(objc,"objc_msgSend");
  void (*stret)(void*,id,SEL)=dlsym(objc,"objc_msgSend_stret");
  if(!sel||!msg||!stret) return 0;
  long zoomed=(long)msg(win,sel("isZoomed"),0);
  if(zoomed && l3_has_saved){
    ((void(*)(id,SEL,L3Rect2,long,long))msg)(win,sel("setFrame:display:animate:"),l3_saved_frame,1,0);
    l3_has_saved=0;
    return 1;
  }
  if(zoomed){ msg(win,sel("zoom:"),0); return 1; }
  stret(&l3_saved_frame,win,sel("frame"));
  id screen=msg(win,sel("screen"),0);
  L3Rect2 vf; stret(&vf,screen,sel("visibleFrame"));
  ((void(*)(id,SEL,L3Rect2,long,long))msg)(win,sel("setFrame:display:animate:"),vf,1,0);
  l3_has_saved=1;
  return 1;
}

/* macOS 27: setStyleMask during window creation traps in _titlebarHeight.
   Defer to next main-runloop turn, after window is shown. */
static void l3_titlebar_async_cb(void* ctx){
  void* w = *(void**)ctx;
  free(ctx);
  l3_mac_titlebar_apply(w);
}
int l3_mac_titlebar(void* sdlwin){
  void* q = dlsym((void*)-2, "_dispatch_main_q");
  void (*async_f)(void*, void*, void (*)(void*)) =
    dlsym((void*)-2, "dispatch_async_f");
  if(!q || !async_f) return l3_mac_titlebar_apply(sdlwin);
  void** ctx = malloc(sizeof(void*));
  if(!ctx) return 0;
  *ctx = sdlwin;
  async_f(q, ctx, l3_titlebar_async_cb);
  return 1;
}

int l3_pick_folder(char* out, int cap){
  void* objc = dlopen("/usr/lib/libobjc.A.dylib",1); if(!objc) return 0;
  SEL (*sel)(const char*) = dlsym(objc,"sel_registerName");
  id (*msg)(id,SEL,id) = dlsym(objc,"objc_msgSend");
  id (*getcls)(const char*) = dlsym(objc,"objc_getClass");
  if(!sel||!msg||!getcls) return 0;
  id panel = msg(getcls("NSOpenPanel"), sel("openPanel"), 0);
  if(!panel) return 0;
  msg(panel, sel("setCanChooseDirectories:"), (id)1);
  msg(panel, sel("setCanChooseFiles:"), (id)0);
  msg(panel, sel("setAllowsMultipleSelection:"), (id)0);
  long r = (long)msg(panel, sel("runModal"), 0);
  if(r != 1) return 0;
  id url = msg(panel, sel("URL"), 0);
  id path = url ? msg(url, sel("path"), 0) : 0;
  const char* s = path ? (const char*)msg(path, sel("UTF8String"), 0) : 0;
  if(!s) return 0;
  strncpy(out, s, cap-1); out[cap-1]=0;
  return 1;
}

static __thread char* l3_body=0; static __thread long l3_body_len=0, l3_body_cap=0;
static __thread char* l3_hdr=0; static __thread long l3_hdr_len=0, l3_hdr_cap=0;
static long l3_append(char** buf,long* len,long* cap,const char* data,long n){
  if(*len+n+1>*cap){ long nc=(*cap?*cap*2:65536); while(nc<*len+n+1) nc*=2;
    *buf=realloc(*buf,nc); if(!*buf) return 0; *cap=nc; }
  memcpy(*buf+*len,data,n); *len+=n; (*buf)[*len]=0; return n;
}
static long l3_write_cb(void* data,long sz,long nm,void* ud){ return l3_append(&l3_body,&l3_body_len,&l3_body_cap,data,sz*nm); }
static long l3_hdr_cb(void* data,long sz,long nm,void* ud){ return l3_append(&l3_hdr,&l3_hdr_len,&l3_hdr_cap,data,sz*nm); }
int l3_curl_perform_collect(void* h){
  void* c=dlopen("/usr/lib/libcurl.4.dylib",1); if(!c) return -1;
  typedef int (*setopt_fn)(void*,int,...);
  setopt_fn setopt=dlsym(c,"curl_easy_setopt");
  int (*perform)(void*)=dlsym(c,"curl_easy_perform");
  if(!setopt||!perform) return -1;
  l3_body_len=0; if(l3_body) l3_body[0]=0;
  l3_hdr_len=0; if(l3_hdr) l3_hdr[0]=0;
  setopt(h,20011,(void*)l3_write_cb);
  setopt(h,20079,(void*)l3_hdr_cb);
  setopt(h,10001,(void*)0);
  setopt(h,10029,(void*)0);
  return perform(h);
}
int l3_curl_last_body(char* out,int cap){
  if(!l3_body||cap<=0) return 0;
  long n=l3_body_len<cap-1?l3_body_len:cap-1;
  memcpy(out,l3_body,n); out[n]=0; return (int)l3_body_len;
}
int l3_curl_last_headers(char* out,int cap){
  if(!l3_hdr||cap<=0) return 0;
  long n=l3_hdr_len<cap-1?l3_hdr_len:cap-1;
  memcpy(out,l3_hdr,n); out[n]=0; return (int)l3_hdr_len;
}


int l3_mac_scale100(void* sdlwin){
  unsigned (*getprops)(void*)=dlsym((void*)-2,"SDL_GetWindowProperties");
  void* (*getptr)(unsigned,const char*,void*)=dlsym((void*)-2,"SDL_GetPointerProperty");
  if(!getprops||!getptr) return 100;
  void* win=getptr(getprops(sdlwin),"SDL.window.cocoa.window",0);
  if(!win) return 100;
  void* objc=dlopen("/usr/lib/libobjc.A.dylib",1); if(!objc) return 100;
  SEL (*sel)(const char*)=dlsym(objc,"sel_registerName");
  double (*msgd)(id,SEL)=dlsym(objc,"objc_msgSend");
  if(!sel||!msgd) return 100;
  double s=msgd(win,sel("backingScaleFactor"));
  if(s<0.5||s>4.0) return 100;
  return (int)(s*100.0+0.5);
}
