// ORB core: see OrbCore.h. Each function follows formula-lab/orb/orb-core.js line for line.
#include "OrbCore.h"
#include <cmath>

namespace mosaic::orb
{
namespace
{
constexpr double PI = 3.141592653589793, TAU = 6.283185307179586, HPI = 1.5707963267948966, LN2 = 0.6931471805599453;
inline double clampd (double v, double a, double b) { return v < a ? a : v > b ? b : v; }
inline uint32_t rngStep (uint32_t s) { return s * 1664525u + 1013904223u; }

// the curves built once from their formulas (u: 0..1 along the curve), fitted into -1..1 keeping their shape
struct Table { std::array<double, 3 * TAB> P {}; int n = 0; };
void fit (double* P, int n)
{
    double m = 1e-9; for (int i = 0; i < 3 * n; ++i) { const double a = P[i] < 0 ? -P[i] : P[i]; if (a > m) m = a; }
    for (int i = 0; i < 3 * n; ++i) P[i] /= m;
}
template <class F> void curve (Table& T, int n, F fn)
{
    T.n = n; double o[3];
    for (int i = 0; i < n; ++i) { fn ((double) i / (n - 1), o, i); T.P[(size_t) (3 * i)] = o[0]; T.P[(size_t) (3 * i + 1)] = o[1]; T.P[(size_t) (3 * i + 2)] = o[2]; }

    fit (T.P.data(), n);
}
struct Tables
{
    Table t[15];
    Tables()
    {
        const double GOLD = PI * (3 - std::sqrt (5.0));
        curve (t[5], TAB, [] (double u, double* o, int) { const double th = u * 6 * TAU; o[0] = u * sin (th); o[1] = -u * cos (th); o[2] = 0; });
        curve (t[6], TAB, [] (double u, double* o, int) { const double v = 2 * u - 1, a = v < 0 ? -v : v, r = std::sqrt (a), th = a * 5 * TAU, s = v < 0 ? -1 : 1; o[0] = s * r * sin (th); o[1] = -s * r * cos (th); o[2] = 0; });
        curve (t[7], 126, [GOLD] (double, double* o, int i) { const int a = i / 6, j = a % 2 ? 5 - i % 6 : i % 6, n = a + 21 * j; const double r = std::sqrt ((n + 0.5) / 126), th = n * GOLD; o[0] = r * sin (th); o[1] = -r * cos (th); o[2] = 0; });
        curve (t[8], 77, [] (double, double* o, int i) { const int j = i / 11, k = j % 2 ? 10 - i % 11 : i % 11; const double r = exp (0.24 * (k - 10)), th = k * 0.42 + j * TAU / 7; o[0] = r * sin (th); o[1] = -r * cos (th); o[2] = 0; });
        curve (t[9], TAB, [] (double u, double* o, int) { const double th = 1.5 + u * 4 * TAU, r = 1.5 / th; o[0] = r * sin (th); o[1] = -r * cos (th); o[2] = 0; });
        curve (t[10], TAB, [] (double u, double* o, int) { const double th = (u - 1) * 5 * TAU, r = exp (0.09 * th); o[0] = r * sin (th); o[1] = -r * cos (th); o[2] = 0; });
        curve (t[11], TAB, [] (double u, double* o, int) { const double th = u * 6 * TAU; o[0] = 2 * u - 1; o[1] = 0.45 * sin (th); o[2] = 0.45 * cos (th); });
        { // Nielsen: x = ci(t), y = si(t) by Simpson steps from t = 1.5
            Table& T = t[12]; const int n = TAB; const double t0 = 1.5, t1 = 30, h = (t1 - t0) / (n - 1); const int sub = 8;
            double si = 1.3246835311721528 - HPI, ci = 0.4703563171953999, tt = t0; T.n = n;
            for (int i = 0; i < n; ++i)
            {
                T.P[(size_t) (3 * i)] = ci; T.P[(size_t) (3 * i + 1)] = -si; T.P[(size_t) (3 * i + 2)] = 0;
                const double d = h / sub;
                for (int k = 0; k < sub; ++k) { const double a = tt, m = tt + d / 2, b = tt + d;
                    ci += d / 6 * (cos (a) / a + 4 * cos (m) / m + cos (b) / b); si += d / 6 * (sin (a) / a + 4 * sin (m) / m + sin (b) / b); tt = b; }
            }
            fit (T.P.data(), n);
        }
        curve (t[13], TAB, [] (double u, double* o, int) { const double tt = u * 6 * TAU; o[0] = tt * cos (tt) + 1.25 * tt; o[1] = tt * sin (tt); o[2] = 0; });
        curve (t[14], TAB, [] (double u, double* o, int) { const int arm = u < 0.5 ? 0 : 1; const double v = arm ? 2 * u - 1 : 1 - 2 * u, th = v * 1.6 * TAU, r = 0.12 + exp (0.18 * th) * 0.04;
            const double a = th + arm * PI; o[0] = r * sin (a); o[1] = -r * cos (a) * 0.82; o[2] = 0; });
        { Table& T = t[13]; double lo = 1e9, hi = -1e9; for (int i = 0; i < T.n; ++i) { lo = std::fmin (lo, T.P[(size_t) (3 * i)]); hi = std::fmax (hi, T.P[(size_t) (3 * i)]); }
          for (int i = 0; i < T.n; ++i) T.P[(size_t) (3 * i)] -= (lo + hi) / 2; fit (T.P.data(), T.n); }
    }
};
const Tables& tables() { static const Tables T; return T; }   // built on first use (Orbit's constructor), not in the audio loop
const double ATT_T[4] { 1.6, 6.1, 5, 40 };
inline bool deep (int k) { return k == 11 || k == 15 || k == 16 || k == 17 || k == 18 || k == 21; }
inline bool isAtt (int k) { return k >= 15 && k <= 18; }

double oscWave (int w, double ph, double pd)
{
    double f = ph - std::floor (ph);
    if (pd > 0) { const double m = 0.5 - 0.45 * pd; f = f < m ? f * 0.5 / m : 0.5 + (f - m) * 0.5 / (1 - m); }
    if (w == 0) return sin (TAU * f);
    if (w == 1) return f < 0.25 ? 4 * f : f < 0.75 ? 2 - 4 * f : 4 * f - 4;
    if (w == 2) return 2 * f - 1;
    const double v = 3 * sin (TAU * f); return v > 1 ? 1 : v < -1 ? -1 : v;
}
inline double foldv (double v, double a) { return a > 0 ? sin (HPI * v * (1 + 4 * a)) : v; }
void att (int k, double x, double y, double z, double* o)
{
    if (k == 15) { o[0] = 10 * (y - x); o[1] = x * (28 - z) - y; o[2] = x * y - 8.0 / 3 * z; }
    else if (k == 16) { o[0] = -y - z; o[1] = x + 0.2 * y; o[2] = 0.2 + z * (x - 5.7); }
    else if (k == 17) { o[0] = (z - 0.7) * x - 3.5 * y; o[1] = 3.5 * x + (z - 0.7) * y; o[2] = 0.6 + 0.95 * z - z * z * z / 3 - (x * x + y * y) * (1 + 0.25 * z) + 0.1 * z * x * x * x; }
    else { o[0] = sin (y) - 0.208186 * x; o[1] = sin (z) - 0.208186 * y; o[2] = sin (x) - 0.208186 * z; }
}
}

const double DIVS[7] { 16, 8, 4, 2, 1, 0.5, 0.25 };
const double STEPS[4] { 1, 0.5, 0.25, 0.125 };

double sin (double x)
{
    const double k = std::floor (x / TAU + 0.5); double r = x - k * TAU;
    if (r > HPI) r = PI - r; else if (r < -HPI) r = -PI - r;
    const double z = r * r;
    return r * (1 + z * (-1.0 / 6 + z * (1.0 / 120 + z * (-1.0 / 5040 + z * (1.0 / 362880 + z * (-1.0 / 39916800 + z * (1.0 / 6227020800 + z * (-1.0 / 1307674368000))))))));
}
double cos (double x) { return sin (x + HPI); }
double exp (double x)
{
    if (x < -700) return 0;
    if (x > 700) x = 700;
    const double k = std::floor (x / LN2 + 0.5), r = x - k * LN2;
    double p = 1; for (int i = 14; i >= 1; --i) p = 1 + r * p / i;
    if (k > 0) for (int i = 0; i < (int) k; ++i) p *= 2; else for (int i = 0; i < (int) -k; ++i) p *= 0.5;
    return p;
}
double log (double x)
{
    if (! (x > 0)) return -745;
    int k = 0; while (x > 2) { x *= 0.5; ++k; } while (x < 1) { x *= 2; --k; }
    const double t = (x - 1) / (x + 1), z = t * t; double p = 1.0 / 19; for (int i = 17; i >= 1; i -= 2) p = 1.0 / i + z * p;
    return k * LN2 + 2 * t * p;
}
double hash (int i, int salt)
{
    uint32_t u = ((uint32_t) (i + 1) * 0x9e3779b1u) ^ ((uint32_t) (salt + 3) * 0x85ebca6bu); u = rngStep (rngStep (u));
    return u / 2147483648.0 - 1;
}
double noise (double s, int salt)
{
    const double fi = std::floor (s); const int i = (int) fi; const double f = s - fi, e = 0.5 - 0.5 * cos (PI * f), a = hash (i, salt);
    return a + (hash (i + 1, salt) - a) * e;
}

// Orbit::Orbit() and ~Orbit(): OrbSacred.cpp (they make and free the SACRED tables)
void orbTables() { tables(); }
void Orbit::reset() { s0 = 1; s1 = 1; s2 = 1; done = 0; shapeWas = -1; stepWas = -2; }
void Orbit::setDraw (const Settings& o) { dn = 0; for (int i = 0; i + 1 < o.dn * 2 && dn < MAXP; i += 2) { dx[(size_t) dn] = o.draw[(size_t) i]; dy[(size_t) dn] = o.draw[(size_t) i + 1]; ++dn; } }
void Orbit::setPath (const Settings& o) { wn = o.wn; for (int i = 0; i < 3 * wn; ++i) w[(size_t) i] = o.path[(size_t) i]; }
void Orbit::along (const double* P, int n, double p, bool closed)
{
    const int m = closed ? n : n - 1; const double s = p * m; const int j = (int) std::floor (s) % m; const double f = s - std::floor (s); const int j2 = closed ? (j + 1) % n : j + 1;
    ox = P[3 * j] + (P[3 * j2] - P[3 * j]) * f; oy = P[3 * j + 1] + (P[3 * j2 + 1] - P[3 * j + 1]) * f; oz = P[3 * j + 2] + (P[3 * j2 + 2] - P[3 * j + 2]) * f;
}
void Orbit::shape (int k, double p)
{
    const double th = TAU * p; oz = 0;
    if (k == 0) { ox = sin (th); oy = -cos (th); }
    else if (k == 1) { ox = sin (th); oy = sin (2 * th); }
    else if (k == 2) { ox = sin (3 * th); oy = sin (2 * th); }
    else if (k == 3) { const double s = p * 5; const double j = std::floor (s); const double f = s - j, a0 = -HPI + j * 4 * PI / 5, a1 = a0 + 4 * PI / 5;
        const double x0 = cos (a0), y0 = sin (a0); ox = x0 + (cos (a1) - x0) * f; oy = y0 + (sin (a1) - y0) * f; }
    else if (k == 4) { const double r = cos (3 * th); ox = r * sin (th); oy = -r * cos (th); }
    else if (k >= 5 && k <= 14) { const Table& T = tables().t[k]; along (T.P.data(), T.n, p, k == 7 || k == 8); }
    else if (k == DRAWN && dn >= 2) { const int n = dn; const double s = p * n; const int j = (int) std::floor (s) % n; const double f = s - std::floor (s); const int j2 = (j + 1) % n;
        ox = dx[(size_t) j] + (dx[(size_t) j2] - dx[(size_t) j]) * f; oy = dy[(size_t) j] + (dy[(size_t) j2] - dy[(size_t) j]) * f; }
    else if (k == WAVE && wn >= 2) along (w.data(), wn, p, false);
    else { ox = 0; oy = 0; }
}
void Orbit::osc (const Osc& q, double t)
{
    const double yb = oscWave (q.wave, q.ratio * t + q.phase + q.index * 0.25 * sin (TAU * t) / TAU * 2, q.pd);
    double x = oscWave (q.wave, t + q.xmod * 0.25 * yb, q.pd), y = oscWave (q.wave, q.ratio * t + q.phase + q.index * 0.25 * sin (TAU * t + q.xmod * yb) / TAU * 2, q.pd);
    if (q.sub > 0) { x = (1 - q.sub) * x + q.sub * sin (PI * t); y = (1 - q.sub) * y + q.sub * cos (PI * t); }
    ox = foldv (x, q.fold); oy = -foldv (y, q.fold); oz = 0;
}
void Orbit::attStep (int k)
{
    const double h = ATT_T[k - 15] / ATT_N, x = s0, y = s1, z = s2;
    att (k, x, y, z, a); att (k, x + 0.5 * h * a[0], y + 0.5 * h * a[1], z + 0.5 * h * a[2], b);
    s0 = x + h * b[0]; s1 = y + h * b[1]; s2 = z + h * b[2];
}
void Orbit::attStart (int k)
{
    if (k == 15) { s0 = 1; s1 = 1; s2 = 20; } else if (k == 16) { s0 = 1; s1 = 1; s2 = 0; }
    else if (k == 17) { s0 = 0.1; s1 = 0; s2 = 0; } else { s0 = 1.1; s1 = 1.1; s2 = -0.01; }
    for (int i = 0; i < ATT_SETTLE * ATT_N; ++i) attStep (k);
}
void Orbit::attPos (int k)
{
    const double x = s0, y = s1, z = s2;
    if (k == 15) { ox = x / 20; oy = -(z - 24) / 20; oz = y / 27; }
    else if (k == 16) { ox = x / 11; oy = -y / 11; oz = z / 12 - 0.5; }
    else if (k == 17) { ox = x / 1.6; oy = -(z - 0.6) / 1.5; oz = y / 1.6; }
    else { ox = x / 4; oy = -y / 4; oz = z / 4; }
    ox = clampd (ox, -1.3, 1.3); oy = clampd (oy, -1.3, 1.3); oz = clampd (oz, -1.3, 1.3);
}
void Orbit::attAt (int k, long long target)
{
    if (k != shapeWas || target < done || target - done > 64LL * ATT_N) { attStart (k); done = target > 64LL * ATT_N ? target - 64LL * ATT_N : 0; shapeWas = k; }
    while (done < target) { attStep (k); ++done; }
    attPos (k);
}
void Orbit::raw (const Settings& o, double beat)
{
    const int k = o.shape; const double ph = beat / (4 * DIVS[o.div]);
    if (isAtt (k)) attAt (k, (long long) std::floor (ph * ATT_N));
    else if (k == OSC)
    {
        double t = ph;
        if (o.dir == 1) t = -ph;
        else if (o.dir == 2) { const double q = ph / 2 - std::floor (ph / 2); t = q < 0.5 ? 2 * q : 2 - 2 * q; }
        osc (o.osc, t);
    }
    else if (k == CHAOS) { ox = 0.75 * noise (ph * 4, 21) + 0.35 * noise (ph * 9.3 + 0.37, 23); oy = 0.75 * noise (ph * 4.6 + 0.5, 22) + 0.35 * noise (ph * 10.1 + 0.71, 24); oz = 0; }
    else { double p = ph - std::floor (ph); if (o.dir == 1) p = 1 - p; else if (o.dir == 2) { const double q = ph / 2 - std::floor (ph / 2); p = q < 0.5 ? 2 * q : 2 - 2 * q; } if (k >= SACRED0) sacred (o, k, p, ph); else shape (k, p); }
}
const double* Orbit::at (const Settings& o, double beat)
{
    const double px = o.x, py = o.y;
    if (o.orbit)
    {
        double X, Y, Z;
        if (o.motion)
        {
            const double sb = STEPS[o.step]; const double qd = std::floor (beat / sb); const long long q = (long long) qd; const double f = beat / sb - qd;
            if (q != stepWas || o.shape != stepShape)
            {
                if (q == stepWas + 1 && o.shape == stepShape) { px0 = px1; py0 = py1; pz0 = pz1; }
                else { raw (o, q > 0 ? (double) (q - 1) * sb : 0); px0 = ox; py0 = oy; pz0 = oz; }
                raw (o, (double) q * sb); px1 = ox; py1 = oy; pz1 = oz; stepWas = q; stepShape = o.shape;
            }
            const double g = o.glide, e = g <= 0 || f >= g ? 1 : 0.5 - 0.5 * cos (PI * f / g);
            X = px0 + (px1 - px0) * e; Y = py0 + (py1 - py0) * e; Z = pz0 + (pz1 - pz0) * e;
        }
        else { raw (o, beat); X = ox; Y = oy; Z = oz; }
        const double ph = beat / (4 * DIVS[o.div]);
        if (o.chaos > 0) { X += o.chaos * noise (ph * 8, 31); Y += o.chaos * noise (ph * 8, 32); }
        return place (o, X, Y, Z);
    }
    out[0] = clampd (px, 0, 1); out[1] = clampd (py, 0, 1); return out;
}
const double* Orbit::place (const Settings& o, double X, double Y, double Z)
{
    if (deep (o.shape)) { const double yw = 0.45, A = X * cos (yw) + Z * sin (yw); Z = Z * cos (yw) - X * sin (yw); X = A; }
    const double tl = (o.tilt + (deep (o.shape) ? 28 : 0)) * PI / 180, ct = cos (tl), st = sin (tl), yy = Y * ct - Z * st;
    const double r = o.rot * PI / 180, cr = cos (r), sr = sin (r);
    out[0] = clampd (o.x + 0.5 * o.size * (X * cr - yy * sr), 0, 1); out[1] = clampd (o.y + 0.5 * o.size * (X * sr + yy * cr), 0, 1); return out;
}

void wellMap (double x, double y, double out[2]) { const double dx = x - 0.5, dy = y - 0.5; out[0] = clampd (0.5 + dx + dy, 0, 1); out[1] = clampd (0.5 + dy - dx, 0, 1); }
void gains (double x, double y, const bool active[4], double g[4], double focus)
{
    const double e = 1 + 4 * focus;
    auto pw = [e] (double w) { return w <= 0 ? 0 : exp (e * log (w)); };
    const double w0 = pw ((1 - x) * (1 - y)), w1 = pw (x * (1 - y)), w2 = pw ((1 - x) * y), w3 = pw (x * y); double s = 0; int n = 0;
    g[0] = active[0] ? w0 : 0; g[1] = active[1] ? w1 : 0; g[2] = active[2] ? w2 : 0; g[3] = active[3] ? w3 : 0;
    for (int k = 0; k < 4; ++k) { s += g[k]; if (active[k]) ++n; }
    for (int k = 0; k < 4; ++k) g[k] = s > 1e-9 ? std::sqrt (g[k] / s) : active[k] ? std::sqrt (1.0 / n) : 0;
}
}
