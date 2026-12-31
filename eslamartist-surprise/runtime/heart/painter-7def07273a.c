#include <math.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#define API __declspec(dllexport)
#else
#define API
#endif
typedef float F;
#define V 12
#define B 32
#define NU 25
#define NS 17
static F PET[V][B][36][NU][9], STA[V][B][36][NS][3];
static F eye[3], Rm[9], FL, cx, cy, LT[3], NEARZ;
static int W, H;
static F *C, *Z;
API void init(const F *p, const F *s) {
    memcpy(PET, p, sizeof PET);
    memcpy(STA, s, sizeof STA);
}
API void begin(F *c, F *z, int w, int h, const F *cam) {
    C = c;
    Z = z;
    W = w;
    H = h;
    memcpy(eye, cam, 12);
    memcpy(Rm, cam + 3, 36);
    FL = cam[12];
    cx = cam[13];
    cy = cam[14];
    memcpy(LT, cam + 15, 12);
    NEARZ = cam[18];
}
static inline F sm(F a, F b, F x) {
    x = (x - a) / (b - a);
    x = x < 0 ? 0 : x > 1 ? 1 : x;
    return x * x * (3 - 2 * x);
}
static inline int prj(const F *p, F *o) {
    F a = p[0] - eye[0], b = p[1] - eye[1], c = p[2] - eye[2];
    F z = -(Rm[6] * a + Rm[7] * b + Rm[8] * c);
    if (z < NEARZ)
        return 0;
    F k = FL / z;
    o[0] = cx + k * (Rm[0] * a + Rm[1] * b + Rm[2] * c);
    o[1] = cy - k * (Rm[3] * a + Rm[4] * b + Rm[5] * c);
    o[2] = z;
    return 1;
}
typedef struct {
    F x, y, z, c[3], u, v, s[3];
} P3;
static int SILK;
static F SJ, SW;
static void tri(const P3 *a, const P3 *b, const P3 *c) {
    F x0 = fminf(a->x, fminf(b->x, c->x)), x1 = fmaxf(a->x, fmaxf(b->x, c->x)), y0 = fminf(a->y, fminf(b->y, c->y)),
      y1 = fmaxf(a->y, fmaxf(b->y, c->y));
    if (x1 < 0 || y1 < 0 || x0 > W - 1 || y0 > H - 1)
        return;
    F A = (b->x - a->x) * (c->y - a->y) - (b->y - a->y) * (c->x - a->x);
    if (fabsf(A) < 1e-6f)
        return;
    F ia = 1 / A;
    int X0 = x0 < 0 ? 0 : (int)ceilf(x0 - .5f), X1 = x1 > W - 1 ? W - 1 : (int)floorf(x1 + .5f),
        Y0 = y0 < 0 ? 0 : (int)ceilf(y0 - .5f), Y1 = y1 > H - 1 ? H - 1 : (int)floorf(y1 + .5f);
    F iz0 = 1 / a->z, iz1 = 1 / b->z, iz2 = 1 / c->z;
    F e = -1e-4f;
    for (int y = Y0; y <= Y1; y++) {
        F py = y;
        F w1r = ((py - a->y) * (a->x - c->x)), w2r = ((py - a->y) * (b->x - a->x));
        for (int x = X0; x <= X1; x++) {
            F px = x - a->x;
            F w1 = (px * (c->y - a->y) + w1r) * ia;
            F w2 = (w2r - px * (b->y - a->y)) * ia;
            F w0 = 1 - w1 - w2;
            if (w0 < e || w1 < e || w2 < e)
                continue;
            F iz = w0 * iz0 + w1 * iz1 + w2 * iz2, z = 1 / iz;
            size_t i = (size_t)y * W + x;
            if (z >= Z[i])
                continue;
            Z[i] = z;
            F *o = C + i * 3;
            for (int k = 0; k < 3; k++)
                o[k] = (w0 * a->c[k] * iz0 + w1 * b->c[k] * iz1 + w2 * c->c[k] * iz2) * z;
            if (SILK) {
                F q0 = w0 * iz0 * z, q1 = w1 * iz1 * z, q2 = w2 * iz2 * z, u = q0 * a->u + q1 * b->u + q2 * c->u,
                  v = q0 * a->v + q1 * b->v + q2 * c->v;
                F hw = SW / z, g = 0;
                for (int l = 0; l < 4; l++) {
                    static const F fr[4] = {23, 61, 157, 389}, am[4] = {.55f, .42f, .34f, .26f},
                                   sh[4] = {9, 14, 10, 7};
                    F wp = v * fr[l] + (2.2f + l) * sinf(u * (6 + 5 * l) + SJ + l) + .5f * sinf(u * (37 + 20 * l));
                    F cyc = fr[l] / hw;
                    F q = 1 - (cyc - .25f) * 1.6f;
                    if (q <= 0)
                        break;
                    if (q > 1)
                        q = 1;
                    F n_ = .5f + .5f * sinf(u * (31 + 17 * l) + v * (7 + l * 9) + l * 2 + SJ);
                    g += am[l] * q * n_ * powf(.5f + .5f * cosf(wp), sh[l]);
                }
                for (int k = 0; k < 3; k++)
                    o[k] += g * (q0 * a->s[k] + q1 * b->s[k] + q2 * c->s[k]);
            }
        }
    }
}
// a soft-edged stroke; over=1 covers, over=0 only adds light
static void seg(const F *a, const F *b, F ha, F hb, const F *ca, const F *cb, F op, int over) {
    F dx = b[0] - a[0], dy = b[1] - a[1], L2 = dx * dx + dy * dy;
    F hm = fmaxf(ha, hb) + 1;
    F x0 = fminf(a[0], b[0]) - hm, x1 = fmaxf(a[0], b[0]) + hm, y0 = fminf(a[1], b[1]) - hm,
      y1 = fmaxf(a[1], b[1]) + hm;
    if (x1 < 0 || y1 < 0 || x0 > W - 1 || y0 > H - 1 || L2 > 4e7f)
        return;
    int X0 = x0 < 0 ? 0 : (int)x0, X1 = x1 > W - 1 ? W - 1 : (int)x1, Y0 = y0 < 0 ? 0 : (int)y0,
        Y1 = y1 > H - 1 ? H - 1 : (int)y1;
    F iL = L2 > 1e-9f ? 1 / L2 : 0;
    int steep = fabsf(dy) > fabsf(dx);
#define PX(x, y)                                                                                                     \
    {                                                                                                                \
        F t = ((x - a[0]) * dx + (y - a[1]) * dy) * iL;                                                              \
        t = t < 0 ? 0 : t > 1 ? 1 : t;                                                                               \
        F ex = x - a[0] - dx * t, ey = y - a[1] - dy * t;                                                            \
        F h = ha + (hb - ha) * t, d = sqrtf(ex * ex + ey * ey), cv = h + .5f - d;                                    \
        if (cv > 0) {                                                                                                \
            if (cv > 1)                                                                                              \
                cv = 1;                                                                                              \
            F z = a[2] + (b[2] - a[2]) * t;                                                                          \
            size_t i = (size_t)(y) * W + (x);                                                                        \
            if (z < Z[i] * 1.0005f) {                                                                                \
                cv *= op;                                                                                            \
                F *o = C + i * 3;                                                                                    \
                if (over) {                                                                                          \
                    for (int k = 0; k < 3; k++)                                                                      \
                        o[k] += ((ca[k] + (cb[k] - ca[k]) * t) - o[k]) * cv;                                         \
                    if (cv > .5f)                                                                                    \
                        Z[i] = z;                                                                                    \
                } else                                                                                               \
                    for (int k = 0; k < 3; k++)                                                                      \
                        o[k] += (ca[k] + (cb[k] - ca[k]) * t) * cv;                                                  \
            }                                                                                                        \
        }                                                                                                            \
    }
    if (L2 > 400) {
        if (steep) {
            F q = dx / dy;
            for (int y = Y0; y <= Y1; y++) {
                F xc = a[0] + (y - a[1]) * q, w = hm * sqrtf(1 + q * q) + 1;
                int l = (int)(xc - w), r = (int)(xc + w) + 1;
                if (l < X0)
                    l = X0;
                if (r > X1)
                    r = X1;
                for (int x = l; x <= r; x++)
                    PX(x, y)
            }
        } else {
            F q = dy / dx;
            for (int x = X0; x <= X1; x++) {
                F yc = a[1] + (x - a[0]) * q, w = hm * sqrtf(1 + q * q) + 1;
                int l = (int)(yc - w), r = (int)(yc + w) + 1;
                if (l < Y0)
                    l = Y0;
                if (r > Y1)
                    r = Y1;
                for (int y = l; y <= r; y++)
                    PX(x, y)
            }
        }
    } else
        for (int y = Y0; y <= Y1; y++)
            for (int x = X0; x <= X1; x++)
                PX(x, y)
}
static void dot(F x, F y, F z, const F *c, F g) {
    int ix = (int)floorf(x), iy = (int)floorf(y);
    F fx = x - ix, fy = y - iy;
    for (int j = 0; j < 2; j++)
        for (int i = 0; i < 2; i++) {
            int X = ix + i, Y = iy + j;
            if (X < 0 || Y < 0 || X >= W || Y >= H)
                continue;
            size_t q = (size_t)Y * W + X;
            if (z > Z[q] * 1.0005f)
                continue;
            F w = (i ? fx : 1 - fx) * (j ? fy : 1 - fy) * g;
            for (int k = 0; k < 3; k++)
                C[q * 3 + k] += c[k] * w;
        }
}
API void glow(const F *p, int n) {
    for (int m = 0; m < n; m++) {
        const F *q = p + m * 7;
        F s[3];
        if (!prj(q, s))
            continue;
        F r = q[3] * FL / s[2];
        if (r < 1.3f) {
            dot(s[0], s[1], s[2], q + 4, r * r * 1.6f + .05f);
            continue;
        }
        if (r > 90)
            r = 90;
        int X0 = s[0] - r * 2.2f, X1 = s[0] + r * 2.2f, Y0 = s[1] - r * 2.2f, Y1 = s[1] + r * 2.2f;
        if (X0 < 0)
            X0 = 0;
        if (Y0 < 0)
            Y0 = 0;
        if (X1 >= W)
            X1 = W - 1;
        if (Y1 >= H)
            Y1 = H - 1;
        for (int y = Y0; y <= Y1; y++)
            for (int x = X0; x <= X1; x++) {
                size_t i = (size_t)y * W + x;
                if (s[2] > Z[i])
                    continue;
                F d = ((x - s[0]) * (x - s[0]) + (y - s[1]) * (y - s[1])) / (r * r);
                F w = expf(-d * 1.6f);
                for (int k = 0; k < 3; k++)
                    C[i * 3 + k] += q[4 + k] * w;
            }
    }
}
// instance: pos3 R9 scale variant bloom deep3 lite3 tip3 gain gold dark stem fade seed swayx swayy   = 30
#define NI 30
static F FG;
static inline F haze(F d) { return expf(-fmaxf(d - 4.2f, 0) * FG) * sm(.03f, .30f, d); }
static void ribbon(const F *I, const F (*Q)[9], int un, int vn, F dark, F fade, F rpx, int j, const F *bg) {
    const F *M = I + 3;
    F sc = I[12];
    const F *dp = I + 15, *lt = I + 18, *tp = I + 21;
    F gain = I[24];
    P3 row[2][100];
    int ok[2][100];
    F fvs[2][100];
    int st = (NU - 1);
    F el[2][3], er[2][3], ecl[2][3], ecr[2][3];
    int eo[2] = {0, 0};
    for (int a = 0; a <= un; a++) {
        F u = (F)a / un, f = u * st;
        int i = f;
        if (i > st - 1)
            i = st - 1;
        F t = f - i;
        F c[3], n[3], s[3], cs[9];
        const F *A = Q[i], *D = Q[i + 1];
        F t2 = t * t, t3 = t2 * t;
        const F *A0 = Q[i ? i - 1 : 0], *D1 = Q[i + 2 <= st ? i + 2 : st];
        for (int k = 0; k < 9; k++) {
            F m0 = (D[k] - A0[k]) * .5f, m1 = (D1[k] - A[k]) * .5f;
            cs[k] =
                (2 * t3 - 3 * t2 + 1) * A[k] + (t3 - 2 * t2 + t) * m0 + (-2 * t3 + 3 * t2) * D[k] + (t3 - t2) * m1;
        }
        memcpy(c, cs, 12);
        memcpy(n, cs + 3, 12);
        memcpy(s, cs + 6, 12);
        int r = a & 1;
        F wl = sqrtf(s[0] * s[0] + s[1] * s[1] + s[2] * s[2]);
        for (int b = 0; b <= vn; b++) {
            F v = 2.f * b / vn - 1, v2 = v * v;
            F ph = u * 30 + j * 1.7f + I[29] * 0 + (v > 0 ? 1.3f : 0);
            F rf = (.026f * sinf(ph) + .014f * sinf(ph * 2.3f + 1)) * v2 * fabsf(v) * sm(.05f, .3f, u) +
                   .30f * wl * (v2 - .5f);
            F q[3], w[3];
            for (int k = 0; k < 3; k++)
                q[k] = c[k] + s[k] * v + n[k] * rf;
            F tl = (.052f * cosf(ph) * v2 + .6f * v) * .9f;
            F nn[3];
            for (int k = 0; k < 3; k++)
                nn[k] = n[k] - s[k] / (wl + 1e-6f) * tl;
            F wn[3];
            for (int k = 0; k < 3; k++) {
                w[k] = I[k] + sc * (M[k * 3] * q[0] + M[k * 3 + 1] * q[1] + M[k * 3 + 2] * q[2]);
                wn[k] = M[k * 3] * nn[0] + M[k * 3 + 1] * nn[1] + M[k * 3 + 2] * nn[2];
            }
            F o[3];
            P3 *p = &row[r][b];
            ok[r][b] = prj(w, o);
            p->x = o[0];
            p->y = o[1];
            p->z = o[2];
            F vx = eye[0] - w[0], vy = eye[1] - w[1], vz = eye[2] - w[2], vl = 1 / sqrtf(vx * vx + vy * vy + vz * vz);
            F nl2 = 1 / sqrtf(wn[0] * wn[0] + wn[1] * wn[1] + wn[2] * wn[2]);
            F fc = fabsf(wn[0] * vx + wn[1] * vy + wn[2] * vz) * vl * nl2,
              ld = (wn[0] * LT[0] + wn[1] * LT[1] + wn[2] * LT[2]) * nl2;
            F lam = .30f + .42f * fmaxf(ld, 0) + .34f * fmaxf(-ld, 0);
            F hx = (vx * vl + LT[0]), hy = (vy * vl + LT[1]), hz = (vz * vl + LT[2]),
              hl = 1 / sqrtf(hx * hx + hy * hy + hz * hz + 1e-9f);
            F sp = powf(fabsf(wn[0] * hx + wn[1] * hy + wn[2] * hz) * nl2 * hl, 28) * .55f;
            F ed = sm(.74f, 1, fabsf(v)), vein = powf(.5f + .5f * cosf(v * 19 + sinf(u * 9 + j) * .5f), 7) * (1 - ed),
              mid = expf(-v2 * 60);
            F k1 = .10f + .50f * ed + .30f * u * u + .26f * vein + .22f * mid;
            F k2 = .60f * sm(.66f, 1, u) * (.35f + .65f * ed) + .30f * ed * ed;
            F fr = (1 - fc);
            fr = fr * fr;
            F rd = sqrtf(q[0] * q[0] + q[1] * q[1] + (q[2] - .1f) * (q[2] - .1f));
            F back = ((w[0] - I[0]) * vx + (w[1] - I[1]) * vy + (w[2] - I[2]) * vz) * vl / sc;
            F ao = (.16f + .84f * sm(.25f, 1.05f, rd)) * (.34f + .66f * sm(-.9f, .5f, back));
            if (dark > .02f)
                ao = ao * (1 - dark) + dark * (.45f + .55f * ao);
            F ed2 = sm(.955f, 1, fabsf(v));
            F dn = (1 - dark * (.90f - .40f * ed2)) * ao;
            F fv = sc > 2.5f ? haze(1 / vl) * I[28] : fade;
            for (int k = 0; k < 3; k++) {
                F cc = dp[k] + (lt[k] - dp[k]) * k1;
                cc += (tp[k] - cc) * k2;
                cc = cc * lam * 1.35f + lt[k] * fr * .55f + (lt[k] * .4f + .25f) * sp;
                cc *= gain * dn;
                p->c[k] = bg[k] + (cc - bg[k]) * fv;
            }
            fvs[r][b] = fv;
            p->u = u;
            p->v = v;
            for (int k = 0; k < 3; k++)
                p->s[k] = (lt[k] * .62f + tp[k] * .16f) * gain * dark * fv * (.25f + .9f * lam) * ao;
        }
        SILK = dark > .02f && sc > 2.5f;
        SJ = j * 1.3f;
        SW = FL * sc * .112f;
        if (a)
            for (int b = 0; b < vn; b++) {
                int r0 = r ^ 1;
                if (ok[r0][b] && ok[r0][b + 1] && ok[r][b] && ok[r][b + 1]) {
                    tri(&row[r0][b], &row[r0][b + 1], &row[r][b]);
                    tri(&row[r0][b + 1], &row[r][b + 1], &row[r][b]);
                }
            }
        if (rpx > 26) {
            for (int e = 0; e < 2; e++) {
                int b = e ? vn : 0, r0 = r ^ 1;
                F h = fmaxf(.45f, .0034f * sc * FL / row[r][b].z);
                if (h > 4.6f)
                    h = 4.6f;
                F cc[2][3];
                for (int q = 0; q < 2; q++)
                    for (int k = 0; k < 3; k++) {
                        F g = (lt[k] * .75f + tp[k] * .55f) * gain * (.55f + .6f * u) * (1 - .35f * dark);
                        cc[q][k] = bg[k] + (g - bg[k]) * fvs[q ? r : r0][b];
                    }
                if (a && ok[r0][b] && ok[r][b]) {
                    F p0[3] = {row[r0][b].x, row[r0][b].y, row[r0][b].z * .9985f},
                      p1[3] = {row[r][b].x, row[r][b].y, row[r][b].z * .9985f};
                    seg(p0, p1, h, h, cc[0], cc[1], .92f, 1);
                }
            }
        }
    }
    SILK = 0;
}
API void lilies(const F *In, int n, const F *bg, F fog) {
    FG = fog;
    for (int m = 0; m < n; m++) {
        const F *I = In + (size_t)m * NI;
        F sc = I[12];
        F o[3], hc[3] = {I[0] + sc * .3f * I[5], I[1] + sc * .3f * I[8], I[2] + sc * .3f * I[11]};
        F a = hc[0] - eye[0], b = hc[1] - eye[1], c = hc[2] - eye[2];
        F zc = -(Rm[6] * a + Rm[7] * b + Rm[8] * c);
        if (zc < -2.4f * sc)
            continue;
        F dist = sqrtf(a * a + b * b + c * c);
        F zz = zc > .3f * sc ? zc : .3f * sc;
        F sx = cx + FL / zz * (Rm[0] * a + Rm[1] * b + Rm[2] * c),
          sy = cy - FL / zz * (Rm[3] * a + Rm[4] * b + Rm[5] * c), R = FL / zz * 2.7f * sc;
        if (sx + R < 0 || sy + R < 0 || sx - R > W || sy - R > H)
            continue;
        F rp = FL * 1.25f * sc / fmaxf(dist, .2f * sc);
        F fade = expf(-fmaxf(dist - 4.2f, 0) * fog) * sm(.10f, .75f, dist) * I[28];
        if (sc < 2.5f && fade < .012f)
            continue;
        F gain = I[24];
        int va = I[13], bl = I[14] * (B - 1) + .5f;
        if (bl < 0)
            bl = 0;
        if (bl > B - 1)
            bl = B - 1;
        const F *M = I + 3;
        if (rp < 1.5f) {
            if (prj(hc, o)) {
                F g[3];
                for (int k = 0; k < 3; k++)
                    g[k] = (I[15 + k] * .4f + I[18 + k] * .42f + I[21 + k] * .12f) * gain * fade;
                dot(o[0], o[1], o[2], g, rp * rp * 1.5f);
            }
            continue;
        }
        // stem
        if (I[27] > 0) {
            F p0[3], p1[3], q0[3], q1[3];
            for (int k = 0; k < 3; k++) {
                p0[k] = I[k];
                p1[k] = I[k] - M[k * 3 + 2] * sc * I[27];
            }
            if (prj(p0, q0) && prj(p1, q1)) {
                F h = .040f * sc * FL / q0[2], h1 = .046f * sc * FL / q1[2];
                F g[3] = {.018f, .085f, .050f}, g1[3];
                for (int k = 0; k < 3; k++) {
                    g[k] = g[k] * .7f + I[18 + k] * .045f * gain;
                    g[k] = bg[k] + (g[k] - bg[k]) * fade;
                    g1[k] = g[k] * .35f;
                }
                F op = h < .5f ? h / .5f : 1;
                seg(q0, q1, fmaxf(h, .35f), fmaxf(h1, .35f), g, g1, op, 1);
                if (h > 2) {
                    F d[2] = {q1[0] - q0[0], q1[1] - q0[1]};
                    F l = 1 / sqrtf(d[0] * d[0] + d[1] * d[1] + 1e-6f);
                    F ox = -d[1] * l * h * .62f, oy = d[0] * l * h * .62f;
                    F e0[3] = {q0[0] + ox, q0[1] + oy, q0[2] * .99f}, e1[3] = {q1[0] + ox, q1[1] + oy, q1[2] * .99f};
                    F r[3];
                    for (int k = 0; k < 3; k++)
                        r[k] = (I[18 + k] * .22f + .02f) * fade * gain;
                    F r1[3] = {r[0] * .3f, r[1] * .3f, r[2] * .3f};
                    seg(e0, e1, h * .22f, h1 * .22f, r, r1, .8f, 1);
                }
            }
        }
        // petals
        if (rp < 13) {
            int st = rp < 5 ? 6 : 4;
            for (int j = 0; j < 36; j++) {
                const F(*Q)[9] = PET[va][bl][j];
                F pv[3];
                int hv = 0;
                F cv_[3] = {0, 0, 0};
                for (int i = 0; i < NU; i += st) {
                    F w[3], q[3];
                    const F *A = Q[i];
                    for (int k = 0; k < 3; k++)
                        w[k] = I[k] + sc * (M[k * 3] * A[0] + M[k * 3 + 1] * A[1] + M[k * 3 + 2] * A[2]);
                    if (!prj(w, q)) {
                        hv = 0;
                        continue;
                    }
                    F wn = 0;
                    for (int k = 0; k < 3; k++)
                        wn += (M[k * 3] * A[3] + M[k * 3 + 1] * A[4] + M[k * 3 + 2] * A[5]) * LT[k];
                    F u = (F)i / (NU - 1);
                    F bk = ((w[0] - I[0]) * (eye[0] - I[0]) + (w[1] - I[1]) * (eye[1] - I[1]) +
                            (w[2] - I[2]) * (eye[2] - I[2])) /
                           (dist * sc);
                    F lam = (.45f + .5f * fabsf(wn)) * (.30f + .70f * sm(-.9f, .5f, bk)), cc[3];
                    for (int k = 0; k < 3; k++) {
                        F g = I[15 + k] + (I[18 + k] - I[15 + k]) * (.38f + .4f * u * u);
                        g += (I[21 + k] - g) * .28f * u * u;
                        g *= lam * gain * 1.15f;
                        cc[k] = bg[k] + (g - bg[k]) * fade;
                    }
                    F h = .085f * sc * FL / q[2];
                    F op = h < .45f ? h / .45f : 1;
                    h = fmaxf(h, .45f);
                    if (hv)
                        seg(pv, q, h, h, cv_, cc, op * .95f, 1);
                    memcpy(pv, q, 12);
                    memcpy(cv_, cc, 12);
                    hv = 1;
                }
            }
        } else {
            int un = rp < 40     ? 8
                     : rp < 130  ? 14
                     : rp < 400  ? 36
                     : rp < 1500 ? 120
                     : rp < 6000 ? 200
                                 : 300,
                vn = rp < 40     ? 2
                     : rp < 130  ? 4
                     : rp < 500  ? 8
                     : rp < 2500 ? 14
                     : rp < 6000 ? 40
                                 : 96;
            for (int j = 0; j < 36; j++)
                ribbon(I, PET[va][bl][j], un, vn, I[26], fade, rp, j, bg);
        }
        // stamens
        int ss = rp < 6 ? 8 : rp < 30 ? 4 : rp < 200 ? 2 : 1;
        if (rp > 2.2f)
            for (int j = 0; j < 36; j++) {
                const F(*Q)[3] = STA[va][bl][j];
                F pv[3], cp[3];
                int hv = 0;
                F q[3];
                for (int i = 0; i < NS; i += ss) {
                    int sub = rp > 500 && i + 1 < NS ? 4 : 1;
                    for (int g = 0; g < sub; g++) {
                        F t = (F)g / sub;
                        const F *A = Q[i], *D = Q[i + 1 < NS ? i + 1 : i];
                        F w[3];
                        for (int k = 0; k < 3; k++) {
                            F l = 0;
                            for (int d = 0; d < 3; d++)
                                l += M[k * 3 + d] * (A[d] + (D[d] - A[d]) * t);
                            w[k] = I[k] + sc * l;
                        }
                        if (!prj(w, q)) {
                            hv = 0;
                            continue;
                        }
                        F u = (i + t) / (NS - 1), cc[3];
                        F bead = .55f + .45f * sinf(u * 90 + j * 2 + I[29]);
                        if (sc > 2.5f) {
                            F e_[3] = {w[0] - eye[0], w[1] - eye[1], w[2] - eye[2]};
                            fade = haze(sqrtf(e_[0] * e_[0] + e_[1] * e_[1] + e_[2] * e_[2])) * I[28];
                        }
                        for (int k = 0; k < 3; k++) {
                            F g_ = (I[18 + k] * .65f + I[21 + k] * .55f * u) * gain * (.6f + .55f * bead);
                            cc[k] = bg[k] + (g_ - bg[k]) * fade;
                        }
                        F h = .0105f * sc * FL / q[2] * (1 - .35f * u);
                        if (h > 5)
                            h = 5;
                        F op = h < .45f ? .30f + .70f * h / .45f : 1;
                        h = fmaxf(h, .45f);
                        if (hv) {
                            seg(pv, q, h, h, cp, cc, op * .9f * sm(0, .16f, fade), 1);
                            if (h > 1.6f) {
                                F k0[3], k1_[3], z0[3] = {pv[0], pv[1], pv[2] * .999f},
                                                 z1[3] = {q[0], q[1], q[2] * .999f};
                                for (int k = 0; k < 3; k++) {
                                    k0[k] = cp[k] * 1.35f + .10f * fade;
                                    k1_[k] = cc[k] * 1.35f + .10f * fade;
                                }
                                seg(z0, z1, h * .34f, h * .34f, k0, k1_, .85f * sm(0, .16f, fade), 1);
                            }
                        }
                        memcpy(pv, q, 12);
                        memcpy(cp, cc, 12);
                        hv = 1;
                    }
                }
                if (hv && I[25] > 0 && fade > .05f) {
                    F g[3] = {1.75f * I[25] * fade * gain, .86f * I[25] * fade * gain, .20f * I[25] * fade * gain};
                    F h = .0165f * sc * FL / q[2];
                    if (h < .7f)
                        dot(q[0], q[1], q[2], g, h * h * 3.0f + .02f);
                    else {
                        const F *A = Q[NS - 1], *D = Q[NS - 2];
                        F e0[3], e1[3], w0[3], w1[3];
                        F tx = A[1] - D[1], ty = D[0] - A[0], tl = 1 / sqrtf(tx * tx + ty * ty + 1e-9f);
                        for (int k = 0; k < 3; k++) {
                            F dd = (M[k * 3] * tx + M[k * 3 + 1] * ty) * tl * .052f * sc;
                            F c_ = I[k] + sc * (M[k * 3] * A[0] + M[k * 3 + 1] * A[1] + M[k * 3 + 2] * A[2]);
                            w0[k] = c_ - dd;
                            w1[k] = c_ + dd;
                        }
                        if (prj(w0, e0) && prj(w1, e1)) {
                            if (h > 22)
                                h = 22;
                            F g2[3] = {g[0] * .45f, g[1] * .40f, g[2] * .4f};
                            F em[3] = {(e0[0] + e1[0]) * .5f, (e0[1] + e1[1]) * .5f, (e0[2] + e1[2]) * .5f};
                            seg(em, e0, h, h * .55f, g, g2, 1, 1);
                            seg(em, e1, h, h * .55f, g, g2, 1, 1);
                        }
                    }
                }
            }
    }
}

API void setv(int v, int b, const F *p, const F *q) {
    memcpy(PET[v][b], p, sizeof PET[v][b]);
    memcpy(STA[v][b], q, sizeof STA[v][b]);
}
// ground: n vertices pos3 col3 mark1, m triangles
API void mesh(const F *v, int n, const int *t, int m) {
    P3 *p = malloc(sizeof(P3) * n);
    char *k = malloc(n);
    for (int i = 0; i < n; i++) {
        F o[3];
        k[i] = prj(v + i * 6, o);
        p[i].x = o[0];
        p[i].y = o[1];
        p[i].z = o[2];
        memcpy(p[i].c, v + i * 6 + 3, 12);
    }
    SILK = 0;
    for (int i = 0; i < m; i++) {
        int a = t[i * 3], b = t[i * 3 + 1], c = t[i * 3 + 2];
        if (k[a] && k[b] && k[c])
            tri(p + a, p + b, p + c);
    }
    free(p);
    free(k);
}
// strands: s of them, q points each: pos3; per strand: w0 w1 c0(3) c1(3) gold fade
API void strands(const F *p, const F *a, int s, int q) {
    for (int m = 0; m < s; m++) {
        const F *A = a + m * 10;
        F pv[3], cp[3];
        int hv = 0;
        F o[3];
        if (A[9] < .02f)
            continue;
        for (int i = 0; i < q; i++) {
            const F *w = p + ((size_t)m * q + i) * 3;
            if (!prj(w, o)) {
                hv = 0;
                continue;
            }
            F u = (F)i / (q - 1), c[3];
            F f = A[9] * sm(.03f, .35f, o[2]);
            for (int k = 0; k < 3; k++)
                c[k] = (A[2 + k] + (A[5 + k] - A[2 + k]) * u) * f;
            F h = (A[0] + (A[1] - A[0]) * u) * FL / o[2];
            if (h > 14)
                h = 14;
            F op = h < .45f ? h / .45f : 1;
            h = fmaxf(h, .45f);
            op *= sm(0, .15f, f);
            if (hv) {
                seg(pv, o, h, h, cp, c, op * .95f, 1);
                if (h > 1.5f) {
                    F k0[3], k1[3], z0[3] = {pv[0], pv[1], pv[2] * .999f}, z1[3] = {o[0], o[1], o[2] * .999f};
                    for (int k = 0; k < 3; k++) {
                        k0[k] = cp[k] * 1.45f + .02f * f;
                        k1[k] = c[k] * 1.45f + .02f * f;
                    }
                    seg(z0, z1, h * .30f, h * .30f, k0, k1, .70f * op, 1);
                }
            }
            memcpy(pv, o, 12);
            memcpy(cp, c, 12);
            hv = 1;
        }
        if (hv && A[8] > 0) {
            F f = A[9] * sm(.03f, .35f, o[2]);
            F g[3] = {1.75f * A[8] * f, .86f * A[8] * f, .20f * A[8] * f};
            F h = A[0] * 1.30f * FL / o[2];
            if (h < .7f)
                dot(o[0], o[1], o[2], g, h * h * 3 + .02f);
            else {
                const F *w = p + ((size_t)m * q + q - 1) * 3, *w2 = w - 3;
                F tx = w[1] - w2[1], ty = w2[0] - w[0], l = 1 / sqrtf(tx * tx + ty * ty + 1e-12f), L = A[0] * 4.2f;
                F e0[3], e1[3], a0[3] = {w[0] - tx * l * L, w[1] - ty * l * L, w[2]},
                                a1[3] = {w[0] + tx * l * L, w[1] + ty * l * L, w[2]};
                if (prj(a0, e0) && prj(a1, e1)) {
                    if (h > 22)
                        h = 22;
                    F g2[3] = {g[0] * .45f, g[1] * .4f, g[2] * .4f};
                    F em[3] = {(e0[0] + e1[0]) * .5f, (e0[1] + e1[1]) * .5f, (e0[2] + e1[2]) * .5f * .999f};
                    seg(em, e0, h, h * .55f, g, g2, 1, 1);
                    seg(em, e1, h, h * .55f, g, g2, 1, 1);
                }
            }
        }
    }
}
API void finish(F *c, const F *b1, const F *b2, int w, int h, F g1, F g2, F ex, unsigned seed, unsigned char *o) {
#define BI(b, s, x, y, k)                                                                                            \
    ({                                                                                                               \
        F fx = ((x) + .5f) / s - .5f, fy = ((y) + .5f) / s - .5f;                                                    \
        fx = fx < 0 ? 0 : fx;                                                                                        \
        fy = fy < 0 ? 0 : fy;                                                                                        \
        int bw = w / s, bh = h / s;                                                                                  \
        int ix = fx, iy = fy;                                                                                        \
        if (ix > bw - 2)                                                                                             \
            ix = bw - 2;                                                                                             \
        if (iy > bh - 2)                                                                                             \
            iy = bh - 2;                                                                                             \
        fx -= ix;                                                                                                    \
        fy -= iy;                                                                                                    \
        fx = fx > 1 ? 1 : fx;                                                                                        \
        fy = fy > 1 ? 1 : fy;                                                                                        \
        const F *q = b + ((size_t)iy * bw + ix) * 3 + k;                                                             \
        (q[0] * (1 - fx) + q[3] * fx) * (1 - fy) + (q[bw * 3] * (1 - fx) + q[bw * 3 + 3] * fx) * fy;                 \
    })
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            size_t i = ((size_t)y * w + x) * 3;
            F v[3], mx = 0;
            F dx = (x - w * .5f) / w, dy = (y - h * .5f) / h;
            F vg = 1 - .55f * (dx * dx + dy * dy);
            unsigned s = seed * 73856093u ^ (unsigned)x * 19349663u ^ (unsigned)y * 83492791u;
            s ^= s >> 13;
            s *= 1274126177u;
            s ^= s >> 16;
            F nz = ((s & 1023) / 1023.f - .5f);
            for (int k = 0; k < 3; k++) {
                v[k] = (c[i + k] + g1 * BI(b1, 4, x, y, k) + g2 * BI(b2, 16, x, y, k)) * ex * vg;
                if (v[k] > mx)
                    mx = v[k];
            }
            F m = 1 / (1 + .30f * mx), e = mx > 1.6f ? (mx - 1.6f) * .06f : 0;
            for (int k = 0; k < 3; k++) {
                F q = v[k] * m + e;
                q = q < 0 ? 0 : q;
                q = powf(q, 1 / 2.15f);
                q = q * q * 1.10f * .62f + q * .38f;
                q += nz * .011f;
                o[i + k] = q <= 0 ? 0 : q >= 1 ? 255 : (unsigned char)(q * 255 + .5f);
            }
        }
}
