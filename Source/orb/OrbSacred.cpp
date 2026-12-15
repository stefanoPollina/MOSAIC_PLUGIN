// ORB: the SACRED shapes (trial 66) and the QUADRUPLE SPIRAL path (trial 69), from formula-lab/orb/orb-core.js's SL and Q9 blocks,
// step for step: each figure from its exact construction (circles, arcs and lines), the point running only along the figure's own
// strokes, then spaced evenly along the whole length (an even speed). The page's own sine and cosine; Math.hypot as V8 computes it;
// atan2, sqrt, exp, log, pow from the C library (V8 uses fdlibm for some of these: a last-bit difference moves a point by ~1e-16).
// The tables are built in fixed buffers made in the constructor (no allocation in the audio loop); the last one built is kept, and a
// new one is built only when the figure, its BLOOM step (1/50) or PETALS change.
#include "OrbCore.h"
#include "OrbSacredConst.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace mosaic::orb
{
void orbTables();
namespace
{
constexpr double PI = 3.141592653589793, TAU = 6.283185307179586, HPI = 1.5707963267948966;
inline double clampd (double v, double a, double b) { return v < a ? a : v > b ? b : v; }
inline double jsRound (double x) { return std::floor (x + 0.5); }
// Math.hypot (V8): the largest magnitude, then the sum of squares of the scaled values with Kahan compensation
inline double jsHypot (double a, double b)
{
    if (std::isinf (a) || std::isinf (b)) return INFINITY; if (std::isnan (a) || std::isnan (b)) return NAN;
    const double x = std::fabs (a), y = std::fabs (b), mx = x > y ? x : y; if (mx == 0) return 0;
    double sum = 0, comp = 0;
    for (double v : { x, y }) { const double n = v / mx, summand = n * n - comp, prel = sum + summand; comp = (prel - sum) - summand; sum = prel; }
    return std::sqrt (sum) * mx;
}
// Math.atan2 as V8 computes it (fdlibm's __ieee754_atan2 and atan, src/base/ieee754.cc): the crossing points round a circle are sorted
// by angle, and a point exactly at the starting angle must fall on the same side of the turn as in the page
inline void words (double d, int32_t& hi, uint32_t& lo) { uint64_t u; std::memcpy (&u, &d, 8); hi = (int32_t) (u >> 32); lo = (uint32_t) u; }
double fdAtan (double x)
{
    static const double atanhi[] = { 4.63647609000806093515e-01, 7.85398163397448278999e-01, 9.82793723247329054082e-01, 1.57079632679489655800e+00 };
    static const double atanlo[] = { 2.26987774529616870924e-17, 3.06161699786838301793e-17, 1.39033110312309984516e-17, 6.12323399573676603587e-17 };
    static const double aT[] = { 3.33333333333329318027e-01, -1.99999999998764832476e-01, 1.42857142725034663711e-01, -1.11111104054623557880e-01, 9.09088713343650656196e-02,
        -7.69187620504482999495e-02, 6.66107313738753120669e-02, -5.83357013379057348645e-02, 4.97687799461593236017e-02, -3.65315727442169155270e-02, 1.62858201153657823623e-02 };
    int32_t hx; uint32_t lx; words (x, hx, lx); const int32_t ix = hx & 0x7fffffff; int id;
    if (ix >= 0x44100000) { if (ix > 0x7ff00000 || (ix == 0x7ff00000 && lx != 0)) return x + x; return hx > 0 ? atanhi[3] + atanlo[3] : -atanhi[3] - atanlo[3]; }
    if (ix < 0x3fdc0000) { if (ix < 0x3e400000) return x; id = -1; }
    else
    {
        x = std::fabs (x);
        if (ix < 0x3ff30000) { if (ix < 0x3fe60000) { id = 0; x = (2.0 * x - 1.0) / (2.0 + x); } else { id = 1; x = (x - 1.0) / (x + 1.0); } }
        else { if (ix < 0x40038000) { id = 2; x = (x - 1.5) / (1.0 + 1.5 * x); } else { id = 3; x = -1.0 / x; } }
    }
    double z = x * x; const double w = z * z;
    const double s1 = z * (aT[0] + w * (aT[2] + w * (aT[4] + w * (aT[6] + w * (aT[8] + w * aT[10])))));
    const double s2 = w * (aT[1] + w * (aT[3] + w * (aT[5] + w * (aT[7] + w * aT[9]))));
    if (id < 0) return x - x * (s1 + s2);
    z = atanhi[id] - ((x * (s1 + s2) - atanlo[id]) - x);
    return hx < 0 ? -z : z;
}
double jsAtan2 (double y, double x)
{
    const double tiny = 1.0e-300, pi_o_4 = 7.8539816339744827900E-01, pi_o_2 = 1.5707963267948965580E+00, pi = 3.1415926535897931160E+00, pi_lo = 1.2246467991473531772E-16;
    int32_t hx, hy; uint32_t lx, ly; words (x, hx, lx); words (y, hy, ly); const int32_t ix = hx & 0x7fffffff, iy = hy & 0x7fffffff;
    if (((uint32_t) ix | ((lx | (0u - lx)) >> 31)) > 0x7ff00000u || ((uint32_t) iy | ((ly | (0u - ly)) >> 31)) > 0x7ff00000u) return x + y;
    if (((hx - 0x3ff00000) | (int32_t) lx) == 0) return fdAtan (y);
    int m = ((hy >> 31) & 1) | ((hx >> 30) & 2);
    if ((iy | (int32_t) ly) == 0) { switch (m) { case 0: case 1: return y; case 2: return pi + tiny; default: return -pi - tiny; } }
    if ((ix | (int32_t) lx) == 0) return hy < 0 ? -pi_o_2 - tiny : pi_o_2 + tiny;
    if (ix == 0x7ff00000)
    {
        if (iy == 0x7ff00000) { switch (m) { case 0: return pi_o_4 + tiny; case 1: return -pi_o_4 - tiny; case 2: return 3.0 * pi_o_4 + tiny; default: return -3.0 * pi_o_4 - tiny; } }
        switch (m) { case 0: return 0.0; case 1: return -0.0; case 2: return pi + tiny; default: return -pi - tiny; }
    }
    if (iy == 0x7ff00000) return hy < 0 ? -pi_o_2 - tiny : pi_o_2 + tiny;
    const int k = (iy - ix) >> 20; double z;
    if (k > 60) { z = pi_o_2 + 0.5 * pi_lo; m &= 1; }
    else if (hx < 0 && k < -60) z = 0.0;
    else z = fdAtan (std::fabs (y / x));
    switch (m) { case 0: return z; case 1: return -z; case 2: return pi - (z - pi_lo); default: return (z - pi_lo) - pi; }
}
struct Pt { double x, y; };
struct Circ { double x, y, r; };
constexpr int CAP = 24000;   // the longest figure (the ribbon: 24 x 601 points)
const int PET_DEF[11] = { 6, 0, 0, 0, 0, 4, 4, 4, 5, 0, 0 };
// the Flower of Life's 19 centres (hexagonal q, w) in the page's order: nearest first, then by angle (fixed: f does not move a centre)
const int HEX19[19][2] = { { 0, 0 }, { 0, -1 }, { 1, -1 }, { 1, 0 }, { 0, 1 }, { -1, 1 }, { -1, 0 }, { -1, -1 }, { 1, -2 }, { 2, -1 }, { 1, 1 }, { -1, 2 }, { -2, 1 }, { 0, -2 }, { 2, -2 }, { 2, 0 }, { 0, 2 }, { -2, 2 }, { -2, 0 } };
}

struct Orbit::Sacred
{
    std::vector<Pt> out, arm, A;           // the figure's points (reserved: CAP)
    std::vector<double> L, T, Q;           // arc length, the table (x y z), the QUADRUPLE SPIRAL's table
    int key = -1, N = 0, qN = 0; double keyB = -1; int keyPet = -1;
    std::vector<Circ> C; std::vector<char> seen; int nSeen = 0;
    struct Nb { int j; Pt q; double k; }; std::vector<Nb> nbStack;
    Sacred() { out.reserve (CAP); arm.reserve (2048); A.reserve (2048); L.resize (CAP); T.resize (3 * 4096); C.reserve (32); seen.resize (32); nbStack.reserve (1024); quad(); }

    void push (double x, double y) { if (out.size() < (size_t) CAP) out.push_back ({ x, y }); }
    static Pt sPt (const Circ& c, double a) { return { c.x + c.r * cos (a), c.y + c.r * sin (a) }; }
    static double sAng (const Circ& c, const Pt& p) { return jsAtan2 (p.y - c.y, p.x - c.x); }
    static double sShort (double a0, double a1) { double d = a1 - a0; while (d > PI) d -= TAU; while (d < -PI) d += TAU; return a0 + d; }
    void sArc (const Circ& c, double a0, double a1, int n = 0)
    {
        if (! n) n = (int) std::max (8.0, std::ceil (std::fabs (a1 - a0) / TAU * 160));
        for (int i = 1; i <= n; ++i) { const Pt q = sPt (c, a0 + (a1 - a0) * i / n); push (q.x, q.y); }
    }
    void sLine (Pt p, Pt q, int n) { for (int i = 1; i <= n; ++i) push (p.x + (q.x - p.x) * i / n, p.y + (q.y - p.y) * i / n); }
    static bool sMeet (const Circ& c1, const Circ& c2, Pt& m0)   // where two circles cross or touch (the page's first point)
    {
        const double dx = c2.x - c1.x, dy = c2.y - c1.y, d = jsHypot (dx, dy); if (d < 1e-9) return false;
        if (std::fabs (d - std::fabs (c1.r - c2.r)) < 1e-6) { const bool b1 = c1.r > c2.r; const Circ& big = b1 ? c1 : c2; const double sg = b1 ? 1 : -1; m0 = { big.x + sg * dx / d * big.r, big.y + sg * dy / d * big.r }; return true; }
        if (std::fabs (d - c1.r - c2.r) < 1e-6) { m0 = { c1.x + dx / d * c1.r, c1.y + dy / d * c1.r }; return true; }
        if (d > c1.r + c2.r || d < std::fabs (c1.r - c2.r)) return false;
        const double a = (c1.r * c1.r - c2.r * c2.r + d * d) / (2 * d), h = std::sqrt (std::max (0.0, c1.r * c1.r - a * a)), mx = c1.x + a * dx / d, my = c1.y + a * dy / d;
        m0 = { mx + h * dy / d, my - h * dx / d }; return true;
    }
    void visit (int i, Pt start)
    {
        seen[(size_t) i] = 1; ++nSeen; const Circ c = C[(size_t) i]; const double a0 = sAng (c, start); push (start.x, start.y); sArc (c, a0, a0 + TAU);
        const size_t base = nbStack.size();
        for (size_t j = 0; j < C.size(); ++j) { if (seen[j]) continue; Pt m; if (sMeet (c, C[j], m)) { const double k = std::fmod (std::fmod (sAng (c, m) - a0, TAU) + TAU, TAU); nbStack.push_back ({ (int) j, m, k }); } }
        std::stable_sort (nbStack.begin() + (long) base, nbStack.end(), [] (const Nb& x, const Nb& y) { return x.k < y.k; });
        const size_t end = nbStack.size();
        for (size_t q = base; q < end; ++q)
        {
            const Nb e = nbStack[q]; if (seen[(size_t) e.j]) continue; const double aq = sAng (c, e.q);
            sArc (c, a0, sShort (a0, aq)); visit (e.j, e.q); sArc (c, aq, sShort (aq, a0));
        }
        nbStack.resize (base);
    }
    bool circleTour()   // crossing circles, each once round from a point it shares with the circle before it
    {
        std::fill (seen.begin(), seen.end(), 0); nSeen = 0; nbStack.clear();
        visit (0, sPt (C[0], -HPI)); return nSeen == (int) C.size();
    }
    void goldArm (int turns, double r0)
    {
        arm.clear(); arm.push_back ({ r0, 0 }); double cx = 0, cy = 0, a = 0, r = r0; const double PHI = (1 + std::sqrt (5.0)) / 2;
        for (int k = 0; k < turns; ++k)
        {
            if (k) { const double px = cx + r * cos (a), py = cy + r * sin (a); r *= PHI; cx = px - r * cos (a); cy = py - r * sin (a); }
            const Circ c { cx, cy, r }; for (int i = 1; i <= 30; ++i) arm.push_back (sPt (c, a + (a + HPI - a) * i / 30)); a += HPI;
        }
    }
    // the figure's points (false: a BLOOM that pulls it apart, as the page's null)
    bool pts (int j, double b, int pet)
    {
        out.clear(); const double f = 0.6 + 0.8 * b;
        if (j == 0) { C.clear(); C.push_back ({ 0, 0, f }); for (int i = 0; i < pet; ++i) C.push_back ({ cos (i * TAU / pet), sin (i * TAU / pet), f }); return circleTour(); }
        if (j == 1) { C.clear(); for (const auto& h : HEX19) { const double q = h[0], w = h[1]; C.push_back ({ q + w / 2, w * std::sqrt (3.0) / 2, f }); } C.push_back ({ 0, 0, 2 + f }); return circleTour(); }
        if (j == 2)
        {
            Pt P[13]; P[0] = { 0, 0 }; for (int k = 0; k < 6; ++k) { const double a = k * PI / 3 - HPI; P[1 + 2 * k] = { 2 * cos (a), 2 * sin (a) }; P[2 + 2 * k] = { 4 * cos (a), 4 * sin (a) }; }
            bool used[13][13] {}; int st[200], sp = 0, circ[200], cn = 0; st[sp++] = 0;
            while (sp) { const int v = st[sp - 1]; int u = -1; for (int q = 0; q < 13; ++q) if (q != v && ! used[v][q]) { u = q; break; }
                if (u < 0) circ[cn++] = st[--sp]; else { used[v][u] = used[u][v] = true; st[sp++] = u; } }
            bool done[13] {}; const double r = std::min (1.4, f); push (P[circ[0]].x, P[circ[0]].y);
            for (int i = 1; i < cn; ++i)
            {
                const int v = circ[i - 1]; const Pt a = P[v], c = P[circ[i]]; const double L0 = jsHypot (c.x - a.x, c.y - a.y);
                if (! done[v]) { done[v] = true; const Pt e { a.x + (c.x - a.x) * r / L0, a.y + (c.y - a.y) * r / L0 }; sLine (a, e, 4); const Circ cc { a.x, a.y, r }; const double a0 = sAng (cc, e); sArc (cc, a0, a0 + TAU); sLine (e, c, 24); }
                else sLine (a, c, 28);
            }
            return true;
        }
        if (j == 3) { C.clear(); for (double r : { 1.5, 2.5, 3.5, 4.5 }) C.push_back ({ 0, 0, r }); for (double r : { 1.0, 2.0, 3.0 }) { C.push_back ({ 0, -1.5, r * f }); C.push_back ({ 0, 1.5, r * f }); } return circleTour(); }
        if (j == 4) { C.clear(); for (double x : { 0.0, -1.0, 1.0, -2.0, 2.0 }) C.push_back ({ x, 0, f }); return circleTour(); }
        if (j == 5) { C.clear(); C.push_back ({ 0, 0, f }); for (int k = 0; k < pet; ++k) { const double a = PI / pet + k * TAU / pet; C.push_back ({ cos (a), sin (a), 1 + f }); } return circleTour(); }
        if (j == 6)
        {
            push (0, 0); const double h = 0.3 + 0.4 * b;
            auto semi = [&] (Pt q0, Pt q1, double sg) { const Circ c { (q0.x + q1.x) / 2, (q0.y + q1.y) / 2, jsHypot (q1.x - q0.x, q1.y - q0.y) / 2 }; const double a0 = sAng (c, q0); sArc (c, a0, a0 + sg * PI, 90); };
            for (int k = 0; k < pet; ++k) { const double a = k * TAU / pet - HPI; const Pt u { cos (a), sin (a) }, m { u.x * h, u.y * h }; semi ({ 0, 0 }, u, -1); semi (u, m, -1); semi (m, { 0, 0 }, 1); }
            return true;
        }
        if (j == 7 || j == 8)
        {
            if (j == 7) goldArm (14, 0.004);
            else
            {
                arm.clear();   // Math.log / Math.exp as the page computed them (OrbSacredConst.h)
                for (int q = 0; q <= 240; ++q) { const double th = sacredconst::WHIRL_TH[q], r = sacredconst::WHIRL_R[q]; arm.push_back ({ r * cos (-th), r * sin (-th) }); }
            }
            const Pt e = arm.back(); const double sc = 1 / jsHypot (e.x, e.y), ea = jsAtan2 (e.y, e.x);
            for (int k = 0; k < pet; ++k)
            {
                const double t = k * TAU / pet - HPI - ea, ct = cos (t), st = sin (t); A.clear();
                for (const auto& q : arm) A.push_back ({ sc * (q.x * ct - q.y * st), sc * (q.x * st + q.y * ct) });
                for (size_t i = A.size(); i-- > 0;) push (A[i].x, A[i].y);
                for (const auto& q : A) push (q.x, q.y);
                sArc ({ 0, 0, 1 }, k * TAU / pet - HPI, (k + 1) * TAU / pet - HPI, 60);
            }
            return true;
        }
        if (j == 9)
        {
            const int n = 28; const double a = 1, bmin = 0.9 - 0.84 * b, tilt = -PI / 5;
            for (int i = 0; i <= n; ++i)
            {
                const double t = (double) i / n, bb = a - (a - bmin) * sin (t * HPI), rot = tilt + t * PI, cr = cos (rot), sr = sin (rot);
                if (i) sArc ({ 0, 0, a }, tilt + (t - 1.0 / n) * PI, rot, 6);
                for (int q = 0; q <= 160; ++q) { const double u = TAU * q / 160, x = a * cos (u), y = bb * sin (u); push (x * cr - y * sr, x * sr + y * cr); }
            }
            sArc ({ 0, 0, a }, tilt + PI, tilt + TAU, 40); return true;
        }
        // the ribbon wave: 24 lines from the top point to the bottom point; down one, up the next
        auto env = [] (double t, int q) { return sacredconst::RIBBON_POW[q] * (0.55 + 0.25 * sin (t * PI * 5 + 0.4) + 0.2 * cos (t * PI * 11 - 0.8)); };   // Math.pow as the page's
        const double W = 340.0 / 315 * f;
        for (int i = 0; i < 24; ++i)
        {
            const double p = (double) i / 23 * 2 - 1; A.clear();
            for (int q = 0; q <= 600; ++q) { const double t = (double) q / 600, cv = sin (t * PI * 11); A.push_back ({ cv * W * env (t, q) * (0.65 + 0.35 * p), 2 * t - 1 + p * 22 / 315 * std::fabs (cv) * sin (PI * t) }); }
            if (i % 2) for (size_t k = A.size(); k-- > 0;) push (A[k].x, A[k].y); else for (const auto& q : A) push (q.x, q.y);
        }
        return true;
    }
    // into the table: centred, the larger side to -1..1, spaced evenly along the whole length, closed
    void build (int j, double b, int pet)
    {
        if (! pts (j, b, pet)) pts (j, 0.5, pet);
        double x0 = 1e9, x1 = -1e9, y0 = 1e9, y1 = -1e9; for (const auto& q : out) { if (q.x < x0) x0 = q.x; if (q.x > x1) x1 = q.x; if (q.y < y0) y0 = q.y; if (q.y > y1) y1 = q.y; }
        const double cx = (x0 + x1) / 2, cy = (y0 + y1) / 2; double m = std::max (x1 - x0, y1 - y0) / 2; if (m == 0 || m != m) m = 1;   // || 1
        const int n = (int) out.size(); L[0] = 0; for (int i = 1; i < n; ++i) L[(size_t) i] = L[(size_t) i - 1] + jsHypot (out[(size_t) i].x - out[(size_t) i - 1].x, out[(size_t) i].y - out[(size_t) i - 1].y);
        N = j == 10 || j == 2 || j == 1 ? 4096 : 1024; double tot = L[(size_t) n - 1]; if (tot == 0 || tot != tot) tot = 1; int k = 0;
        for (int i = 0; i < N; ++i)
        {
            const double t = tot * i / N; while (k < n - 2 && L[(size_t) k + 1] < t) ++k; const double sg = L[(size_t) k + 1] - L[(size_t) k], fr = sg > 1e-12 ? (t - L[(size_t) k]) / sg : 0;
            T[(size_t) (3 * i)] = (out[(size_t) k].x + (out[(size_t) k + 1].x - out[(size_t) k].x) * fr - cx) / m; T[(size_t) (3 * i + 1)] = (out[(size_t) k].y + (out[(size_t) k + 1].y - out[(size_t) k].y) * fr - cy) / m; T[(size_t) (3 * i + 2)] = 0;
        }
    }
    // the QUADRUPLE SPIRAL: the skin's four arms (NORTH, EAST, SOUTH, WEST), in to each eye and back out
    void quad()
    {
        const double WR = 0.3, WP[4][2] = { { 0.5, 0.5 - WR }, { 0.5 + WR, 0.5 }, { 0.5 - WR, 0.5 }, { 0.5, 0.5 + WR } }; std::vector<Pt> P; P.reserve (2000);
        for (int k : { 0, 1, 3, 2 })
        {
            const double ex = WP[k][0], ey = WP[k][1], a0 = jsAtan2 (0.5 - ey, 0.5 - ex); std::vector<Pt> a2;
            for (int i = 0; i <= 240; ++i) { const double t = (double) i / 240, r = WR * sacredconst::QUAD_POW[i] + 0.012 * t, a = a0 + 1.35 * TAU * t; a2.push_back ({ 2 * (ex + r * cos (a) - 0.5), 2 * (ey + r * sin (a) - 0.5) }); }
            for (const auto& q : a2) P.push_back (q); for (size_t i = a2.size(); i-- > 0;) P.push_back (a2[i]);
        }
        const int n = (int) P.size(); std::vector<double> LL ((size_t) n, 0.0); for (int i = 1; i < n; ++i) LL[(size_t) i] = LL[(size_t) i - 1] + jsHypot (P[(size_t) i].x - P[(size_t) i - 1].x, P[(size_t) i].y - P[(size_t) i - 1].y);
        qN = 2048; Q.assign ((size_t) 3 * qN, 0.0); const double tot = LL[(size_t) n - 1]; int j = 0;
        for (int i = 0; i < qN; ++i)
        {
            const double t = tot * i / qN; while (j < n - 2 && LL[(size_t) j + 1] < t) ++j; const double g = LL[(size_t) j + 1] - LL[(size_t) j], f = g > 1e-12 ? (t - LL[(size_t) j]) / g : 0;
            Q[(size_t) (3 * i)] = P[(size_t) j].x + (P[(size_t) j + 1].x - P[(size_t) j].x) * f; Q[(size_t) (3 * i + 1)] = P[(size_t) j].y + (P[(size_t) j + 1].y - P[(size_t) j].y) * f;
        }
    }
};

Orbit::Orbit() { orbTables(); reset(); sc = new Sacred(); }
Orbit::~Orbit() { delete sc; }

void Orbit::sacred (const Settings& o, int k, double p, double ph)
{
    if (k == QUAD) { along (sc->Q.data(), sc->qN, p, true); return; }
    const int j = k - SACRED0; if (j < 0 || j > 10) { ox = 0; oy = 0; oz = 0; return; }
    const double b = jsRound (clampd (o.bloom + 0.5 * o.breathe * sin (TAU * ph), 0, 1) * 50) / 50;
    const int pet = PET_DEF[j] ? (o.petals >= 3 ? o.petals : PET_DEF[j]) : 0;
    if (sc->key != j || sc->keyB != b || sc->keyPet != pet) { sc->build (j, b, pet); sc->key = j; sc->keyB = b; sc->keyPet = pet; }
    along (sc->T.data(), sc->N, p, true);
}
} // namespace mosaic::orb
