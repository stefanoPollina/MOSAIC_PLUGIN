// RESONANT ELEMENTS, DRUMS & VOICING (trial 61): elements-dsp.js's DV blocks, line for line, in the same arithmetic order.
// CONDITIONS (heat, damp, hide, fur, back), the re-voiced skin (Bessel strike weights, the open back, the back of the drum, the mallet
// resting on a ringing skin), ENHANCE (LOW 808 / kick / sub / bass, skin, presence, warmth) and the drone flutes. Nothing allocates.
#include "ElementsCore.h"
#include <algorithm>
#include <cmath>

namespace mosaic::elements
{
namespace
{
constexpr double TAU = 2 * 3.14159265358979323846;
constexpr double BA_PI = 3.141592653589793, BA_TAU = 6.283185307179586, BA_HPI = 1.5707963267948966, BA_LN2 = 0.6931471805599453;
inline double clampd (double v, double a, double b) { return v < a ? a : v > b ? b : v; }
inline double jsRound (double x) { return std::floor (x + 0.5); }
// the page's own sine and exp (as ElementsBreath.cpp)
inline double baSin (double x)
{
    const double k = std::floor (x / BA_TAU + 0.5); double r = x - k * BA_TAU;
    if (r > BA_HPI) r = BA_PI - r; else if (r < -BA_HPI) r = -BA_PI - r;
    const double z = r * r;
    return r * (1 + z * (-1.0 / 6 + z * (1.0 / 120 + z * (-1.0 / 5040 + z * (1.0 / 362880 + z * (-1.0 / 39916800 + z * (1.0 / 6227020800 + z * (-1.0 / 1307674368000))))))));
}
inline double baExp (double x)
{
    if (x < -700) return 0; if (x > 700) x = 700;
    const double k = std::floor (x / BA_LN2 + 0.5), r = x - k * BA_LN2;
    double p = 1; for (int i = 14; i >= 1; --i) p = 1 + r * p / i;
    if (k > 0) for (int i = 0; i < (int) k; ++i) p *= 2; else for (int i = 0; i < (int) -k; ++i) p *= 0.5;
    return p;
}

// HIDE: deer, goat, calf, elk, horse, buffalo
constexpr double H_MASS[6] = { 0.72, 0.85, 1, 1.3, 1.6, 1.9 }, H_RING[6] = { 0.72, 0.9, 1, 1.25, 1.45, 1.6 }, H_SLOPE[6] = { 0.12, -0.05, 0, 0.05, 0.1, 0.14 };
constexpr double H_HI[6] = { -0.1, 0.3, 0, -0.18, -0.3, -0.38 }, H_UN[6] = { 0.003, 0.0035, 0.004, 0.0055, 0.0065, 0.0075 };
constexpr double H_SENS[6] = { 1.15, 0.85, 1.35, 0.75, 0.6, 0.5 }, H_ATK[6] = { 0.7, 0.82, 1, 1.35, 1.7, 2 };
double at (const double* t, double h)
{
    const double x0 = h * 5, xr = jsRound (x0), x = std::abs (x0 - xr) < 1e-9 ? xr : x0;
    const int i = x >= 5 ? 4 : (int) std::floor (x); const double fr = x - i;
    return fr == 0 ? t[i] : t[i] + (t[i + 1] - t[i]) * fr;
}
constexpr double REV[8] = { 0.5, 1.7, 1.5, 0.6, 1.25, 1.2, 1.2, 1.1 };
constexpr int ORD[8] = { 0, 1, 2, 0, 3, 1, 4, 2 };
constexpr double ALPHA[8] = { 2.404825557695773, 3.831705970207512, 5.135622301840683, 5.520078110286311, 6.380161895923984, 7.015586669815619, 7.588342434503805, 8.417244140399865 };
constexpr double AMP[8] = { 1.25, 0.45, 0.28, 0.36, 0.14, 0.1, 0.05, 0.04 };
double besJ (int m, double x)
{
    double f = 1; for (int i = 2; i <= m; ++i) f *= i; double term = 1 / f, h = x / 2, hm = 1; for (int i = 0; i < m; ++i) hm *= h;
    double sum = 0; const double q = -h * h; for (int k = 0; k < 40; ++k) { sum += term; term *= q / ((k + 1) * (double) (k + 1 + m)); } return sum * hm;
}
double shape (int k, double r)
{
    double e = 0; for (int j = -4; j <= 4; ++j) { double rr = r + j * 0.02; if (rr < 0) rr = -rr; if (rr > 0.98) rr = 0.98; const double y = besJ (ORD[k], ALPHA[k] * rr); e += y * y; }
    return std::sqrt (e / 9);
}
struct Peaks { double pk[8]; double eref; Peaks() { for (int k = 0; k < 8; ++k) { double mx = 0; for (int i = 0; i <= 98; ++i) { const double y = shape (k, i / 100.0); if (y > mx) mx = y; } pk[k] = mx; }
    eref = 0; for (int k = 0; k < 8; ++k) eref += AMP[k] * AMP[k]; } };
const Peaks& peaks() { static const Peaks p; return p; }
constexpr double RATTLE_F[3] = { 700, 1150, 1600 };
void bq (std::array<double, 5>& o, int type, double f, double dB, double q, double sr)   // type 0 low shelf, 1 peak, 2 high shelf
{
    const double A = std::pow (10.0, dB / 40), w = TAU * f / sr, cs = std::cos (w), sn = std::sin (w);
    double b0, b1, b2, a0, a1, a2;
    if (type == 1) { const double al = sn / (2 * q); b0 = 1 + al * A; b1 = -2 * cs; b2 = 1 - al * A; a0 = 1 + al / A; a1 = -2 * cs; a2 = 1 - al / A; }
    else
    {
        const double al = sn / 2 * 1.4142135623730951, s = 2 * std::sqrt (A) * al;
        if (type == 0) { b0 = A * ((A + 1) - (A - 1) * cs + s); b1 = 2 * A * ((A - 1) - (A + 1) * cs); b2 = A * ((A + 1) - (A - 1) * cs - s); a0 = (A + 1) + (A - 1) * cs + s; a1 = -2 * ((A - 1) + (A + 1) * cs); a2 = (A + 1) + (A - 1) * cs - s; }
        else { b0 = A * ((A + 1) + (A - 1) * cs + s); b1 = -2 * A * ((A - 1) + (A + 1) * cs); b2 = A * ((A + 1) + (A - 1) * cs - s); a0 = (A + 1) - (A - 1) * cs + s; a1 = 2 * ((A - 1) - (A + 1) * cs); a2 = (A + 1) - (A - 1) * cs - s; }
    }
    o = { b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0 };
}
constexpr uint64_t DRONE_ID = 0xD7000000000000ull;   // + k: the drone pipes' note ids
}

// CONDITIONS: the weather on a rawhide head, and the hide itself (as RECore.cond)
const Core::Cond& Core::cond()
{
    const double heat = P.heat, wet = P.wet, h = P.hide; const int fur = P.fur ? 1 : 0, rv = P.bright ? 0 : 1;
    if (heat == ckHeat && wet == ckWet && h == ckHide && fur == ckFur && rv == ckRv) return cv;
    const double x = heat - 0.5, s = at (H_SENS, h);
    const double we = wet > 0.5 ? (wet - 0.5) * std::max (0.0, 1 - 1.2 * std::max (0.0, x)) : wet - 0.5;
    const double soak = we > 0 ? we * 2 : 0, dry = we < 0 ? -we * 2 : 0;
    const double over = heat > 0.75 ? (heat - 0.75) * 4 : 0;
    const double lt = s * (1.2 * x - 0.8 * soak + 0.35 * dry);
    const double sig = at (H_MASS, h) * (1 + 0.2 * soak);
    const double hi = at (H_HI, h) + 0.9 * over - 0.6 * soak + 0.15 * dry - 0.3 * fur;
    cv.pit = std::pow (2.0, lt / 2) / std::sqrt (sig);
    cv.ring = at (H_RING, h) * std::pow (2.0, 0.8 * lt) * std::pow (2.0, -1.6 * soak) * (fur ? 0.65 : 1.0);
    cv.slope = at (H_SLOPE, h) + 0.5 * soak - 0.15 * dry - 0.15 * over + 0.3 * fur;
    cv.un = rv ? at (H_UN, h) * (1 + 0.8 * soak) : 0.0;
    cv.low = 1 - 0.45 * over; cv.hi = hi < -0.9 ? -0.9 : hi;
    cv.atk = at (H_ATK, h) * (1 + 0.5 * soak) * std::pow (2.0, -0.4 * lt);
    cv.glide = std::pow (2.0, -0.7 * lt) * (1 + 0.5 * soak);
    ckHeat = heat; ckWet = wet; ckHide = h; ckFur = fur; ckRv = rv;
    return cv;
}

// where the head is struck: each mode by its own Bessel shape there, the set held to the drum's energy (as RECore.memW)
double Core::memW (int k, double pos)
{
    if (k >= 8) return 1;
    if (pos != wKey)
    {
        const auto& pk = peaks(); wKey = pos; double e = 0;
        for (int j = 0; j < 8; ++j) { wTab[(size_t) j] = shape (j, 0.9 * pos) / pk.pk[j]; e += AMP[j] * AMP[j] * wTab[(size_t) j] * wTab[(size_t) j]; }
        double g = std::sqrt (pk.eref / (e > 1e-12 ? e : 1e-12)); if (g > 2.5) g = 2.5; for (int j = 0; j < 8; ++j) wTab[(size_t) j] *= g;
    }
    return wTab[(size_t) k];
}
double Core::memT (int k, double pos) { return (k < 8 ? REV[k] : 1.0) * std::pow (2.0, (pos - 0.5) * 0.9); }

// each hit on a re-voiced skin: the open back, the mallet resting on a skin still ringing, the BACK (as RECore.memOn)
void Core::memOn (Voice& v, const Instrument& I, int note, double v01, bool fresh, bool struck)
{
    const double f1 = noteHz (I, note) * cond().pit; const int bk = P.back;
    if (fresh || ! v.mb) { v.h1l = v.h2l = v.h1r = v.h2r = 0; v.cbA = v.cbB = v.cbC = v.cbD = 0; v.le = 0; v.ln1 = v.ln2 = v.ln3 = v.ln4 = v.ln5 = 0; v.rtX.fill (0); v.rtE = 0; v.rtl1 = v.rtl2 = 0; v.chk = 0; }
    v.mb = true; v.hpA = 1 - std::exp (-TAU * 0.5 * f1 / sr);
    if (! fresh && struck) { v.chk = (int) std::max (1.0, jsRound (0.005 * sr)); v.chkG = std::exp (std::log (0.5) / v.chk); }
    v.bk = bk < 0 ? 0 : bk; v.bAmpRef = v.amp;
    if (v.bk == 1) { const double w1 = TAU * 185 / sr, w2 = TAU * 185 * 2.756 / sr, R1 = std::exp (-6.907755 / (0.3 * sr)), R2 = std::exp (-6.907755 / (0.18 * sr));
        v.bc1 = R1 * std::cos (w1); v.bs1 = R1 * std::sin (w1); v.bc2 = R2 * std::cos (w2); v.bs2 = R2 * std::sin (w2); }
    if (v.bk == 2) { v.lA = 1 - std::exp (-1 / (0.001 * sr)); v.lR = 1 - std::exp (-1 / (0.03 * sr)); v.lH = 1 - std::exp (-TAU * 300 / sr); v.lL = 1 - std::exp (-TAU * 650 / sr); }
    if (v.bk == 3)
    {
        if (struck) { v.rtE = 1; v.rtV = 0.35 + 0.65 * v01; }
        v.rtLA = 1 - std::exp (-TAU * 1000 / sr); v.rtD = std::exp (-1 / (0.12 * sr)); v.rtP = 250 / sr; const double Rr = std::exp (-6.907755 / (0.03 * sr));
        for (int j = 0; j < 3; ++j) { const double f = RATTLE_F[j]; v.rtc[(size_t) j] = Rr * std::cos (TAU * f / sr); v.rts[(size_t) j] = Rr * std::sin (TAU * f / sr); }
    }
}
void Core::memBack (Voice& v, double l, double r, double nz)
{
    v.h1l += (l - v.h1l) * v.hpA; double xl = l - v.h1l; v.h2l += (xl - v.h2l) * v.hpA; xl -= v.h2l;
    v.h1r += (r - v.h1r) * v.hpA; double xr = r - v.h1r; v.h2r += (xr - v.h2r) * v.hpA; xr -= v.h2r;
    const double m = 0.5 * (xl + xr); double add = 0;
    if (v.bk == 1)
    {
        const double a = v.cbA, b = v.cbB; v.cbA = v.bc1 * a - v.bs1 * b + 0.002 * m; v.cbB = v.bs1 * a + v.bc1 * b;
        const double c = v.cbC, d = v.cbD; v.cbC = v.bc2 * c - v.bs2 * d + 0.0012 * m; v.cbD = v.bs2 * c + v.bc2 * d; add = v.cbB + v.cbD;
    }
    else if (v.bk == 2)
    {
        const double e = m > 0 ? m : -m; v.le += (e - v.le) * (e > v.le ? v.lA : v.lR);
        const double t2 = m - 0.6 * v.le; v.ln1 += (nz - v.ln1) * v.lH; const double hp = nz - v.ln1; v.ln2 += (hp - v.ln2) * v.lL; v.ln3 += (v.ln2 - v.ln3) * v.lL; v.ln4 += (v.ln3 - v.ln4) * v.lL; v.ln5 += (v.ln4 - v.ln5) * v.lL;
        add = t2 > 0 ? v.ln5 * t2 * 5 : 0.0;
    }
    else if (v.bk == 3 && v.rtE > 1e-4)
    {
        v.rtE *= v.rtD; auto& x = v.rtX; double imp = 0;
        const double u = (nz + 1) * 0.5; if (u < v.rtP * v.rtE) imp = v.bAmpRef * v.rtV * v.rtE * 0.2 * (std::fmod (u * 977, 1.0) - 0.5);
        for (int j = 0; j < 3; ++j) { const size_t a2 = (size_t) (2 * j), b2 = a2 + 1; const double a = x[a2], b = x[b2]; x[a2] = v.rtc[(size_t) j] * a - v.rts[(size_t) j] * b + imp; x[b2] = v.rts[(size_t) j] * a + v.rtc[(size_t) j] * b; add += x[b2] * (j == 0 ? 1.0 : j == 1 ? 0.7 : 0.45); }
        v.rtl1 += (add - v.rtl1) * v.rtLA; v.rtl2 += (v.rtl1 - v.rtl2) * v.rtLA; add = v.rtl2 * 2.2;
    }
    v.ol = (xl + add) * 1.45; v.orr = (xr + add) * 1.45;
}

// LOW under each note: 808, KICK or SUB (as RECore.lowOn / lowTick)
void Core::lowOn (Voice& v, const Instrument& I, int note, double v01, bool struck)
{
    const int m = P.low == 1 ? 1 : P.low == 2 ? 2 : P.low == 3 ? 3 : 0;
    if (! m || ! struck || I.core == 2 || I.hasBreath) { if (! m) v.lowA = 0; return; }
    const double f1 = noteHz (I, note) * (I.core == 1 ? cond().pit : 1.0), sweep = m == 1 ? 12 : m == 2 ? 24 : 0;
    const double dec = (m == 1 ? 0.7 : m == 2 ? 0.28 : 0.9) * std::pow (2.0, (P.tail - 0.5) * 1.5);
    v.lowF = 0.5 * f1 / sr; v.lowSw = sweep * 0.05776226504666211;
    v.lowS = 1; v.lowSD = baExp (-1 / ((m == 1 ? 0.05 : 0.025) * sr)); v.lowD = baExp (-1 / (dec * sr));
    v.lowA = v.amp * P.lowAmt * (m == 2 ? 2.2 : 1.6) * (0.35 + 0.65 * v01); v.lowAt = 0; v.lowAtN = (int) std::max (1.0, jsRound (0.0015 * sr));
    if (! (v.lowPh >= 0)) v.lowPh = 0; v.lowC = 0; v.lowR = 1;
}
double Core::lowTick (Voice& v)
{
    if ((v.lowC++ & 15) == 0) v.lowR = v.lowSw > 0 ? baExp (v.lowSw * v.lowS) : 1.0;
    v.lowS *= v.lowSD; v.lowPh += v.lowF * v.lowR; if (v.lowPh >= 1) v.lowPh -= 1;
    const double a = v.lowAt < v.lowAtN ? (double) (++v.lowAt) / v.lowAtN : 1.0;
    const double y = v.lowA * a * baSin (6.283185307179586 * v.lowPh); v.lowA *= v.lowD; return y;
}

// the whole output: BASS shelf, WARMTH's low-mid, SKIN, PRESENCE, then WARMTH's saturation (as RECore.bodyFx)
bool Core::bodyActive() const { return (P.low == 4 && P.lowAmt > 0) || P.skin != 0.5 || P.presence != 0.5 || P.warmth > 0; }
void Core::bodyFx (float* L, float* R, int off, int n)
{
    if (P.low != bqLow || P.lowAmt != bqLowAmt || P.skin != bqSkin || P.presence != bqPres || P.warmth != bqWarm)
    {
        bqLow = P.low; bqLowAmt = P.lowAmt; bqSkin = P.skin; bqPres = P.presence; bqWarm = P.warmth; bqN = 0;
        if (P.low == 4 && P.lowAmt > 0) bq (bqC[(size_t) bqN++], 0, 120, 12 * P.lowAmt, 0.7, sr);
        if (P.warmth > 0) bq (bqC[(size_t) bqN++], 1, 250, 2 * P.warmth, 0.8, sr);
        if (P.skin != 0.5) bq (bqC[(size_t) bqN++], 1, 450, (P.skin - 0.5) * 20, 0.9, sr);
        if (P.presence != 0.5) bq (bqC[(size_t) bqN++], 2, 3000, (P.presence - 0.5) * 20, 0.7, sr);
    }
    const bool on = bodyActive(); bodyOn = on;
    if (! on) { bqS.fill (0); return; }
    const double w = P.warmth, dr = 1 + 1.5 * w;
    for (int j = 0; j < bqN; ++j)
    {
        const auto& c = bqC[(size_t) j]; const double b0 = c[0], b1 = c[1], b2 = c[2], a1 = c[3], a2 = c[4]; const size_t o = (size_t) j * 4;
        double zl1 = bqS[o], zl2 = bqS[o + 1], zr1 = bqS[o + 2], zr2 = bqS[o + 3];
        for (int i = off; i < off + n; ++i)
        {
            const double x = L[i], y = b0 * x + zl1; zl1 = b1 * x - a1 * y + zl2; zl2 = b2 * x - a2 * y; L[i] = (float) y;
            const double xr = R[i], yr = b0 * xr + zr1; zr1 = b1 * xr - a1 * yr + zr2; zr2 = b2 * xr - a2 * yr; R[i] = (float) yr;
        }
        bqS[o] = zl1; bqS[o + 1] = zl2; bqS[o + 2] = zr1; bqS[o + 3] = zr2;
    }
    if (w > 0) for (int i = off; i < off + n; ++i)
    {
        double x = (double) L[i] * dr; if (x > 3) x = 3; else if (x < -3) x = -3; const double yl = x * (27 + x * x) / (27 + 9 * x * x);
        double z = (double) R[i] * dr; if (z > 3) z = 3; else if (z < -3) z = -3; const double yr = z * (27 + z * z) / (27 + 9 * z * z);
        L[i] = (float) ((double) L[i] + w * (yl / dr * (1 + 0.25 * w) - (double) L[i])); R[i] = (float) ((double) R[i] + w * (yr / dr * (1 + 0.25 * w) - (double) R[i]));
    }
}

// the page's expr message: pressure, and a re-voiced skin drum re-tunes (pressing the skin raises it and damps it)
void Core::setPressureExpr (double pr)
{
    setPressure (pr);
    if (! P.bright && instruments()[(size_t) P.inst].core == 1) ++ver;
}

// DRONE FLUTES: the melody pipe, and on the first key the drone pipes (their own instruments) on the same breath (as the page's wrapper)
void Core::droneOn (uint64_t id, int note, double vel)
{
    const auto& I = instruments()[(size_t) P.inst];
    const bool first = dN == 0;
    bool there = false; for (int i = 0; i < dN; ++i) if (dHeld[(size_t) i] == id) there = true;
    if (! there && dN < 16) dHeld[(size_t) dN++] = id;
    noteOn0 (id, note, vel);
    if (! first) return;
    const int tpc = P.tonic >= 0 ? P.tonic : (int) I.ba.tonic, root = note - ((((note - tpc) % 12) + 12) % 12), inst = P.inst;
    dInst = inst;
    for (int k = 0; k < I.drones; ++k)
    {
        const int m = k == 0 ? P.drone1 : P.drone2; if (m <= 0) continue;
        const int dn = m == 2 ? root - 12 : m == 3 ? root - 5 : root;
        const int pipe = dronePipe (inst, k); if (pipe < 0) continue;
        const int keep = P.inst; P.inst = pipe;
        noteOn0 (DRONE_ID + (uint64_t) k, dn, std::max (1.0, jsRound (clampd (vel, 1, 127) * P.droneLvl)));
        P.inst = keep;
    }
}
void Core::droneOff (uint64_t id)
{
    noteOff0 (id);
    int at = -1; for (int i = 0; i < dN; ++i) if (dHeld[(size_t) i] == id) { at = i; break; }
    if (at < 0) return;
    for (int i = at + 1; i < dN; ++i) dHeld[(size_t) (i - 1)] = dHeld[(size_t) i]; --dN;
    if (dN == 0 && dInst >= 0)
        for (int k = 0; k < 2; ++k) { const int pipe = dronePipe (dInst, k); if (pipe < 0) continue; const int keep = P.inst; P.inst = pipe; noteOff0 (DRONE_ID + (uint64_t) k); P.inst = keep; }
}
int Core::dronePipe (int inst, int k)
{
    // "<flute>~d<k>": looked up once per flute (instrument ids never change), so nothing allocates while playing
    static int cache[64][2]; static bool made = false;
    if (! made) { const auto& t = instruments(); for (size_t i = 0; i < t.size() && i < 64; ++i) for (int d = 0; d < 2; ++d) cache[i][d] = instrumentIndex (t[i].id + "~d" + std::to_string (d)); made = true; }
    return inst >= 0 && inst < 64 ? cache[inst][k] : -1;
}
} // namespace mosaic::elements
