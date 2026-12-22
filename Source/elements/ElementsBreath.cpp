// RESONANT ELEMENTS, BREATH & AIR (trial 57): elements-dsp.js's BA block, line for line, in the same arithmetic order.
// Only + - * / sqrt floor and comparisons (the page's own sine, exp and atan), so with FMA contraction off (CMakeLists) the
// renders are the page's to the bit. No allocation here: the delay lines are made in the Core's constructor.
#include "ElementsCore.h"
#include <algorithm>
#include <cmath>

namespace mosaic::elements
{
namespace
{
constexpr double BA_PI = 3.141592653589793, BA_TAU = 6.283185307179586, BA_HPI = 1.5707963267948966, BA_LN2 = 0.6931471805599453;
inline uint32_t rngStep (uint32_t s) { return s * 1664525u + 1013904223u; }
inline double baSin (double x)
{
    const double k = std::floor (x / BA_TAU + 0.5); double r = x - k * BA_TAU;
    if (r > BA_HPI) r = BA_PI - r; else if (r < -BA_HPI) r = -BA_PI - r;
    const double z = r * r;
    return r * (1 + z * (-1.0 / 6 + z * (1.0 / 120 + z * (-1.0 / 5040 + z * (1.0 / 362880 + z * (-1.0 / 39916800 + z * (1.0 / 6227020800 + z * (-1.0 / 1307674368000))))))));
}
inline double baCos (double x) { return baSin (x + BA_HPI); }
inline double baExp (double x)
{
    if (x < -700) return 0; if (x > 700) x = 700;
    const double k = std::floor (x / BA_LN2 + 0.5), r = x - k * BA_LN2;
    double p = 1; for (int i = 14; i >= 1; --i) p = 1 + r * p / i;
    if (k > 0) for (int i = 0; i < (int) k; ++i) p *= 2; else for (int i = 0; i < (int) -k; ++i) p *= 0.5;
    return p;
}
inline double baExp2 (double y) { return baExp (y * BA_LN2); }
inline double baAtan (double x)
{
    const bool neg = x < 0; if (neg) x = -x; const bool inv = x > 1; if (inv) x = 1 / x;
    x = x / (1 + std::sqrt (1 + x * x)); x = x / (1 + std::sqrt (1 + x * x));
    const double z = x * x; double p = 1.0 / 23; for (int i = 21; i >= 1; i -= 2) p = 1.0 / i - z * p;
    const double r = 4 * x * p; const double a = inv ? BA_HPI - r : r; return neg ? -a : a;
}
inline double baTan (double x) { return baSin (x) / baCos (x); }
inline double baJet (double x) { return x >= 1 ? 2.0 / 3 : x <= -1 ? -2.0 / 3 : x - x * x * x / 3; }
inline double baLpDelay (double a, double w) { return baAtan ((1 - a) * baSin (w) / (1 - (1 - a) * baCos (w))) / w; }
inline double baRead (const std::vector<double>& buf, int L, int w, double d)
{
    const double pos = w - d; const double fi = std::floor (pos); const int i = (int) fi; const double t = pos - fi;
    int i0 = i - 1; if (i0 < 0) i0 += L; int i1 = i0 + 1; if (i1 >= L) i1 -= L; int i2 = i1 + 1; if (i2 >= L) i2 -= L; int i3 = i2 + 1; if (i3 >= L) i3 -= L;
    const double tm1 = t - 1, tm2 = t - 2, tp1 = t + 1;
    return -t * tm1 * tm2 / 6 * buf[(size_t) i0] + tp1 * tm1 * tm2 / 2 * buf[(size_t) i1] - tp1 * t * tm2 / 2 * buf[(size_t) i2] + tp1 * t * tm1 / 6 * buf[(size_t) i3];
}
constexpr int BA_PENTA[6] = { 0, 3, 5, 7, 10, 12 };
inline double baDeg (double j) { return 12 * std::floor (j / 5) + BA_PENTA[(((int) std::fmod (j, 5.0)) + 5) % 5]; }
inline double baZ (double x) { return x < 1e-15 && x > -1e-15 ? 0 : x; }
constexpr double BA_VOWELS[5][2] = { { 320, 800 }, { 500, 1000 }, { 750, 1250 }, { 500, 1800 }, { 300, 2300 } };
// THE CHAMBER (trial 85): the five mouths' areas (cm2, glottis .. lips) for oo oh ah eh ee, their formants, and the tube's constants
constexpr double WG_V[5][12] = { { 2.0, 3.0, 4.8, 6.0, 4.5, 1.2, 1.5, 2.8, 4.5, 5.2, 2.2, 1.4 }, { 1.8, 1.5, 1.2, 1.8, 2.5, 1.6, 2.2, 3.8, 5.5, 6.5, 4.0, 2.5 },
    { 1.6, 1.2, 1.0, 1.4, 2.8, 4.5, 6.2, 7.5, 8.2, 8.5, 7.8, 6.5 }, { 1.8, 2.5, 3.8, 4.5, 4.0, 2.6, 1.8, 1.5, 2.2, 3.5, 4.2, 4.5 }, { 2.0, 4.5, 6.5, 7.5, 6.0, 2.2, 0.9, 0.6, 0.8, 1.8, 2.8, 3.2 } };
constexpr double WG_F[5][2] = { { 320, 800 }, { 500, 1000 }, { 750, 1250 }, { 500, 1800 }, { 300, 2300 } };
constexpr int WG_MAX = 64; constexpr double WG_AB = 7, WG_MZ = 0.4, WG_LOOP = 0.125, WG_OG = 3, WG_BELL = 650, WG_BODY = 0.35;
inline double clampd (double v, double a, double b) { return v < a ? a : v > b ? b : v; }
}

double Core::baSemi (const Instrument& I, int note, Voice& v) const
{
    int n = note; v.rel = -1;
    if (P.snap)
    {
        const int t = P.tonic >= 0 ? P.tonic : (int) I.ba.tonic, rel = ((n - t) % 12 + 12) % 12; int best = 0, bd = 99;
        for (int i = 0; i < 6; ++i) { const int d = BA_PENTA[i] > rel ? BA_PENTA[i] - rel : rel - BA_PENTA[i]; if (d < bd) { bd = d; best = BA_PENTA[i]; } }
        n = n - rel + best; v.rel = best == 12 ? 0 : best;
    }
    return n + I.transpose + 12 * P.octave;
}

void Core::baInit (Voice& v, const Instrument& I)
{
    const auto& A = I.ba;
    v.vrng = rngStep (rng ^ 0x0b1ea7u); rng = rngStep (rng);
    v.ba = true; v.n = 0; v.ng = 0; v.part = false; std::fill (v.bb.begin(), v.bb.end(), 0.0); std::fill (v.jb.begin(), v.jb.end(), 0.0); v.wi = 0; v.tick = 0; v.gT = 0;
    v.started = false; v.held = false; v.B = 0; v.Bt = 0; v.lp = 0; v.reg = A.reg0; v.D = 0; v.J = 0; v.Dt = 2; v.Jt = 2;
    v.nl = 0; v.chA = 0; v.y1 = 0; v.y2 = 0; v.pb = 0; v.rx = 0; v.dx = 0; v.dy = 0; v.fa1 = 0; v.fa2 = 0; v.fb1 = 0; v.fb2 = 0;
    v.c1 = 0; v.c2 = 0; v.cPrev = 0; v.cLast = -1; v.cCnt = 0; v.cN = 0; v.cPer = 0; v.cf = A.pull; v.per0 = 100; v.vph = 0; v.gph = 0; v.pph = 0;
    for (int k = 0; k < 4; ++k) { v.re[(size_t) k] = 0; v.im[(size_t) k] = 0; v.c[(size_t) k] = 0; v.s[(size_t) k] = 0; }
    v.Bm = 1;
    v.vel = 0; v.tongue = 0; v.semi = 0; v.semiT = 0; v.rel = -1; v.fs = 440; v.Ts = 100; v.bias = 0; v.growl = 0; v.vw = 0; v.kick = 0; v.bpe = 0; v.bpd = 0;
    // the phrase (trial 59)
    v.pI = -1; v.pCyc = -1e9; v.pK = 0; v.pT = 0; v.pDur = 0; v.pG = 1; v.pV = 0.85; v.pFl = 0; v.pTr = 0; v.pGl = 0.02; v.pVr = 0; v.pBT = 0; v.pB = 0;
    v.vox = 0; v.fph = 0; v.hum = 0; v.hph = 0; v.hw = 0; v.f1c = 500; v.f2c = 1000; v.f1T = 500; v.f2T = 1000;
    if (P.mouth && (double) t - mSyncT > 2 * sr) mBeat = 0;   // no SEQ clock: the phrase starts on the note
}

void Core::baOn0 (uint64_t id, int note, double vel)
{
    const auto& I = instruments()[(size_t) P.inst]; const double v01 = clampd (vel / 127, 0, 1);
    int k = 0; for (int i = 0; i < baN; ++i) if (baIds[(size_t) i] != id) { baIds[(size_t) k] = baIds[(size_t) i]; baNotes[(size_t) k] = baNotes[(size_t) i]; baInst[(size_t) k] = baInst[(size_t) i]; ++k; }
    baN = k;
    if (baN >= 16) { for (int i = 1; i < 16; ++i) { baIds[(size_t) i - 1] = baIds[(size_t) i]; baNotes[(size_t) i - 1] = baNotes[(size_t) i]; baInst[(size_t) i - 1] = baInst[(size_t) i]; } baN = 15; }
    baIds[(size_t) baN] = id; baNotes[(size_t) baN] = note; baInst[(size_t) baN] = P.inst; ++baN;
    Voice* vp = nullptr; for (auto& x : voices) if (x.active && x.ba && ! (x.fade > 0) && x.inst == P.inst) { vp = &x; break; }
    const bool legato = vp && vp->held;
    if (! vp) { vp = alloc(); baInit (*vp, I); }
    Voice& v = *vp;
    v.id = id; v.note = note; v.age = ++ageCount; v.inst = P.inst; v.active = true; v.fade = 0; v.gainNow = 1; v.sustained = false;
    const int e = P.excite; v.excite = e == Strike || e == Flam || e == Scrape ? Blow : e == Roll ? Pulse : e == Rub ? Swell : e == Breathe ? Sigh : e;
    v.semiT = baSemi (I, note, v);
    if (! v.started) v.semi = v.semiT;
    if (! legato) { v.vel = v01; v.gT = 0; v.tongue = 1; v.pph = 0; v.started = true; }
    v.held = true;
}

bool Core::baOff0 (uint64_t id)
{
    int at = -1; for (int i = 0; i < baN; ++i) if (baIds[(size_t) i] == id) { at = i; break; }
    if (at >= 0) { for (int i = at + 1; i < baN; ++i) { baIds[(size_t) i - 1] = baIds[(size_t) i]; baNotes[(size_t) i - 1] = baNotes[(size_t) i]; baInst[(size_t) i - 1] = baInst[(size_t) i]; } --baN; baIds[(size_t) baN] = 0; baInst[(size_t) baN] = -1; }
    bool any = false;
    for (auto& v : voices)
    {
        if (! (v.active && v.ba && v.held && v.id == id)) continue;
        any = true;
        int j = baN - 1; while (j >= 0 && baInst[(size_t) j] != v.inst) --j;
        if (j >= 0) { v.id = baIds[(size_t) j]; v.note = baNotes[(size_t) j]; v.semiT = baSemi (instruments()[(size_t) v.inst], v.note, v); }
        else if (sustainOn) v.sustained = true; else release (v);
    }
    return at >= 0 || any;
}

void Core::baControl0 (Voice& v, const Instrument& I)
{
    const auto& A = I.ba; const double dt = 32 / sr; const bool air = A.kind == 0; const int Lb = (int) v.bb.size();
    const double t = (double) v.gT / sr, T = 4 * baExp2 (-3 * P.rate); const int ex = v.excite;
    double g = 1, droop = 0;
    if (ex == Swell) { const double k = t / T; g = k >= 1 ? 1 : 0.15 + 0.85 * k * k * (3 - 2 * k); }
    else if (ex == Sigh) { if (t < 0.06) g = 0.2 + 0.8 * t / 0.06; else { g = 0.3 + 0.7 * baExp (-(t - 0.06) / (0.5 * T)); droop = -0.5 * (1 - g); } }
    else if (ex == Pulse)
    {
        v.pph += dt * 0.6 * baExp2 (3 * P.rate); v.pph -= std::floor (v.pph);
        if (air) { const double h = 0.5 - 0.5 * baCos (BA_TAU * v.pph); g = 0.45 + 0.55 * h * h; }
        else g = 0.82 + 0.3 * (v.pph < 0.2 ? baSin (BA_PI * v.pph / 0.2) : 0) - 0.14 * (v.pph > 0.6 ? baSin (BA_PI * (v.pph - 0.6) / 0.4) : 0);
        if (! air && P.mouth && P.mN > 0) g = 0.92;   // trial 83: a phrase plays: it does the breathing
    }
    else if (ex == Cascade) g = 1 + 1.4 * baExp (-t / (0.12 + 0.45 * (1 - P.rate)));
    const double base = (0.15 + 0.85 * P.force) * (0.4 + 0.6 * v.vel);
    double bt = base * g; const double pc = press * P.pressDepth; if (pc > bt) bt = pc;
    v.vph += dt * 5.2; v.vph -= std::floor (v.vph); const double vib = P.vibrato * baSin (BA_TAU * v.vph);
    bt *= 1 + 0.12 * vib;
    v.chA = v.tongue * A.chiff * base * baExp (-t / 0.025);
    if (v.chA < 1e-5) { v.chA = 0; v.tongue = 0; }
    v.Bt = v.held || v.sustained ? bt : 0;
    const double ob = baExp2 ((P.overblow - 0.5) * 1.5); const int r0 = A.reg0;
    int r = v.reg;
    while (r < A.reg1 && v.B > A.up[r - r0] * ob) ++r;
    while (r > r0 && v.B < 0.82 * A.up[r - 1 - r0] * ob) --r;
    v.reg = r;
    v.semi += (v.semiT - v.semi) * (1 - baExp (-dt / 0.045));
    const double b = bendPos * P.bendDepth; double off = 2 * b;
    if (P.snap && v.rel >= 0)
    {
        int at = 0; for (int i = 0; i < 5; ++i) if (BA_PENTA[i] == v.rel) at = i;
        const double x = at + b, f = std::floor (x), fr = x - f;
        off = baDeg (f) + fr * (baDeg (f + 1) - baDeg (f)) - v.rel;
    }
    const double meri = A.meri != 0 && b < 0 ? (-b > 1 ? 1 : -b) : 0;
    const double semi = v.semi + off + droop + 0.1 * vib + v.pB;
    const double f1 = 440 * baExp2 ((semi - 69) / 12) / A.keyReg;
    const double fsd = air ? r * f1 : (2 * r - 1) * f1;
    const double fc = A.lp * baExp2 ((P.material - 0.5) * 2) * (1 - 0.45 * meri);
    v.a = 1 - baExp (-BA_TAU * (fc < 0.45 * sr ? fc : 0.45 * sr) / sr);
    const double gl = 1 - (1 - A.g) * baExp2 ((0.5 - P.decay) * 2); v.g = gl < 0.5 ? 0.5 : gl > 0.9995 ? 0.9995 : gl;
    const double w = BA_TAU * (fsd < 0.45 * sr ? fsd : 0.45 * sr) / sr, per0 = air ? sr / f1 : sr / (2 * f1);
    if (v.cf > 0.35) v.cf = 0.35; else if (v.cf < -0.35) v.cf = -0.35;
    v.per0 = per0; double D = per0 * (1 + v.cf) - baLpDelay (v.a, w); if (D < 3) D = 3; else if (D > Lb - 6) D = Lb - 6;
    v.Dt = D; if (v.D == 0) v.D = D;
    if (air) { double J = 0.5 * (sr / f1) / r; if (J < 2) J = 2; else if (J > Lb - 6) J = Lb - 6; v.Jt = J; if (v.J == 0) v.J = J; }
    v.fs = fsd; v.Ts = sr / fsd; v.bias = (P.position - 0.5) * 0.6;
    { const double gk = baTan (BA_PI * (fsd < 0.45 * sr ? fsd : 0.45 * sr) / sr); v.ta1 = 1 / (1 + gk * (gk + 0.2)); v.ta2 = gk * v.ta1; v.ta3 = gk * v.ta2; }
    v.an = 1 - baExp (-BA_TAU * A.airLp / sr);
    v.airG = A.air * (0.2 + 1.6 * P.air) * (1 + 1.5 * meri);
    v.turb = A.noise * (0.4 + 1.2 * P.air) * (1 + meri);
    if (! air)
    {
        v.bpd = baExp (-1 / (0.02 * sr));
        if (v.B > 0.2 && v.bpe < 0.03 * v.B) { if (++v.kick >= 36) { v.y1 += 0.15; v.kick = 0; } } else v.kick = 0;
        const double fl = fsd * A.lipR * baExp2 ((P.position - 0.5) * 0.4), wl = BA_TAU * fl / sr, Rl = baExp (-BA_PI * fl / (A.Q * sr));
        v.lb1 = 2 * Rl * baCos (wl); v.lb2 = Rl * Rl; v.gk = (1 - v.lb1 + v.lb2) * A.k;
        v.gw = BA_TAU * f1 * 1.5 / sr; v.growl = P.growl;
        v.hr = 1 - baExp (-BA_TAU * 150 / sr);
        if (A.mouth)
        {
            const double x = P.vowel * 4; const int i0 = std::floor (x) > 3 ? 3 : (int) std::floor (x); const double fr = x - i0;
            const double F1 = BA_VOWELS[i0][0] + fr * (BA_VOWELS[i0 + 1][0] - BA_VOWELS[i0][0]), F2 = BA_VOWELS[i0][1] + fr * (BA_VOWELS[i0 + 1][1] - BA_VOWELS[i0][1]);
            const double g1 = baTan (BA_PI * F1 / sr), g2 = baTan (BA_PI * F2 / sr), k1 = 1.0 / 5, k2 = 1.0 / 8;
            v.fA1 = 1 / (1 + g1 * (g1 + k1)); v.fA2 = g1 * v.fA1; v.fA3 = g1 * v.fA2; v.fB1 = 1 / (1 + g2 * (g2 + k2)); v.fB2 = g2 * v.fB1; v.fB3 = g2 * v.fB2;
            v.vw = 0.75;
        }
        for (int k = 0; k < A.nbell; ++k)
        {
            const double bf = fsd * A.bell[k][0], R = bf < 0.45 * sr ? baExp (-6.907755278982137 / (A.bell[k][2] * sr)) : 0, wb = BA_TAU * bf / sr;
            v.c[(size_t) k] = R * baCos (wb); v.s[(size_t) k] = R * baSin (wb); v.gi[(size_t) k] = A.bell[k][1] * (1 - R);
        }
    }
    mouthControl (v, I);
}

void Core::baRender (Voice& v, float* L, float* R, int off, int n)
{
    const auto& I = instruments()[(size_t) v.inst]; const auto& A = I.ba; const bool air = A.kind == 0; auto& bb = v.bb; auto& jb = v.jb; const int Lb = (int) bb.size();
    const double atk = 1 - baExp (-1 / (0.012 * sr)), rel = 1 - baExp (-1 / ((0.03 + 0.3 * (1 - P.damp)) * sr)), sm = 1 - baExp (-1 / (0.004 * sr));
    const double G = I.gain * A.out * 0.25; const int nb = A.nbell;
    uint32_t rg = v.vrng; double peak = 0; mG0 = v.gT;
    const double tmG = baTan (BA_PI * 2400 / sr), tmK = 1.41421356, tmH = 1 / (1 + tmK * tmG + tmG * tmG), tmA = 1 - baExp (-1 / (0.0008 * sr)), tmR = 1 - baExp (-1 / (0.06 * sr));
    for (int i = 0; i < n; ++i)
    {
        if (v.tick == 0) baControl (v, I);
        v.tick = (v.tick + 1) & 31; ++v.gT;
        v.B += (v.Bt - v.B) * (v.Bt > v.B ? atk : rel);
        v.D += (v.Dt - v.D) * sm;
        rg = rngStep (rg); const double nz = rg / 2147483648.0 - 1;
        v.nl += (nz - v.nl) * v.an;
        const double B = v.B * v.Bm * bpHum (v); const int wi = v.wi, wp = wi == 0 ? Lb - 1 : wi - 1;
        double s, o;
        if (air)
        {
            v.J += (v.Jt - v.J) * sm;
            const double b = baRead (bb, Lb, wp, v.D - 1);
            v.lp += v.a * (b - v.lp); const double y = v.g * v.lp;
            jb[(size_t) wi] = -y + (v.turb * B + v.chA) * v.nl * 4;
            const double j = baRead (jb, Lb, wi, v.J);
            bb[(size_t) wi] = B * baJet (A.K * j + v.bias) + A.ke * y;
            s = y; o = y + (v.airG * B + v.chA * 0.5) * v.nl * 4;
        }
        else
        {
            v.gph += v.gw; if (v.gph > BA_PI) v.gph -= BA_TAU;
            const double gm = v.growl > 0 ? v.growl * (0.5 * baSin (v.gph) + 0.6 * v.nl) : 0;
            const double pm2 = B * A.pmax * (1 + gm) + v.turb * B * v.nl;
            const double pr = baRead (bb, Lb, wp, v.D - 1);
            if (v.wgOn)   // TRACT (trial 85): the mouth is a tube; the lips see Z bore + Z mouth in series
            {
                double* F = v.wgFw[(size_t) v.wgPar].data(); double* NF = v.wgFw[(size_t) (v.wgPar ^ 1)].data();
                double* Bw = v.wgBw[(size_t) v.wgPar].data(); double* NB = v.wgBw[(size_t) (v.wgPar ^ 1)].data();
                const double* rr = v.wgR.data(); const int N = v.wgN; const double Zm = v.wgZm;
                const double pmp = F[N - 1];
                const double yl = v.lb1 * v.y1 - v.lb2 * v.y2 + v.gk * (v.wgPm - v.pb); v.y2 = v.y1; v.y1 = yl;
                double h = A.h0 + yl; if (h < 0) h = 0; else if (h > 1) h = 1;
                const double dv = 2 * pmp - pm2; v.wgDl += (dv - v.wgDl) * v.wgDc; const double dh = dv - v.wgDl, Zl = Zm * WG_LOOP, pme = pm2 + 0.6 * WG_LOOP * dh;
                const double q = pme - pr, zh = (A.Z + Zl) * h, su = (-zh + std::sqrt (zh * zh + 4 * (q >= 0 ? q : -q))) / 2, U = q >= 0 ? h * su : -h * su;
                v.pb = pr + A.Z * U; v.wgPm = pm2 - Zl * U;
                v.wgD2 += (dh - v.wgD2) * v.wgDc; v.wgD3 += (dh - v.wgD2 - v.wgD3) * v.wgDc; v.wgOut = -WG_OG * A.Z / (A.Z + Zm) * (dh - v.wgD2 - v.wgD3);
                const double gx = Bw[0] - 0.5 * pm2; v.wgGl += (gx - v.wgGl) * v.wgGc; NF[0] = 0.5 * pm2 - v.wgGl + v.wgRg * (gx - v.wgGl);
                for (int k = 0; k < N - 1; ++k) { const double w = rr[k] * (F[k] - Bw[k + 1]); NF[k + 1] = F[k] + w; NB[k] = Bw[k + 1] + w; }
                NB[N - 1] = pmp - Zm * U;
                v.wgPar ^= 1;
            }
            else
            {
                const double yl = v.lb1 * v.y1 - v.lb2 * v.y2 + v.gk * (pm2 - v.pb); v.y2 = v.y1; v.y1 = yl;
                double h = A.h0 + yl; if (h < 0) h = 0; else if (h > 1) h = 1;
                const double q = pm2 - pr, zh = A.Z * h, su = (-zh + std::sqrt (zh * zh + 4 * (q >= 0 ? q : -q))) / 2;
                v.pb = pr + A.Z * (q >= 0 ? h * su : -h * su);
            }
            v.lp += v.a * (v.pb - v.lp); bb[(size_t) wi] = -v.g * v.lp;
            s = v.pb;
            if (v.wgOn) { const double so = s - v.g * v.lp + v.wgOut; v.rx += (s - v.rx) * v.hr; o = WG_BODY * ((s - v.rx) * 2 + 0.25 * s) + 2 * so; }
            else { v.rx += (s - v.rx) * v.hr; o = (s - v.rx) * 2 + 0.25 * s; }
            if (A.mouth && ! v.wgOn)
            {
                double x3 = o - v.fa2, x1 = v.fA1 * v.fa1 + v.fA2 * x3, x2 = v.fa2 + v.fA2 * v.fa1 + v.fA3 * x3; v.fa1 = 2 * x1 - v.fa1; v.fa2 = 2 * x2 - v.fa2; const double f1o = x1;
                x3 = o - v.fb2; x1 = v.fB1 * v.fb1 + v.fB2 * x3; x2 = v.fb2 + v.fB2 * v.fb1 + v.fB3 * x3; v.fb1 = 2 * x1 - v.fb1; v.fb2 = 2 * x2 - v.fb2;
                o = o * (1 - 0.6 * v.vw) + v.vw * (1.6 * f1o + 1.1 * x1);
            }
            for (int k = 0; k < nb; ++k) { const size_t K = (size_t) k; const double a = v.re[K], bk = v.im[K]; v.re[K] = v.c[K] * a - v.s[K] * bk + o * v.gi[K] * 8; const double y = v.s[K] * a + v.c[K] * bk; v.im[K] = y; o += y; }
            if (v.growl > 0) o += v.growl * 0.12 * B * baSin (v.gph);
            o += v.airG * B * v.nl * 4;
        }
        v.wi = wi + 1 >= Lb ? 0 : wi + 1;
        {
            const double x3 = s - v.c2, x1 = v.ta1 * v.c1 + v.ta2 * x3, x2 = v.c2 + v.ta2 * v.c1 + v.ta3 * x3; v.c1 = 2 * x1 - v.c1; v.c2 = 2 * x2 - v.c2;
            const double ax = x1 < 0 ? -x1 : x1; v.bpe = ax > v.bpe ? ax : v.bpe * v.bpd;
            v.cCnt += 1;
            if (v.cPrev < 0 && x1 >= 0)
            {
                const double tc = v.cCnt - 1 + v.cPrev / (v.cPrev - x1);
                if (v.cLast >= 0)
                {
                    const double per = tc - v.cLast;
                    const bool steady = per > 0.86 * v.Ts && per < 1.16 * v.Ts && B > 0.08 && (per - v.cPer < 0.02 * v.Ts && v.cPer - per < 0.02 * v.Ts);
                    v.cPer = per;
                    if (steady && (! air || v.reg == 1)) { if (++v.cN > 6) v.cf -= 0.35 * (per - v.Ts) / v.per0; }
                    else v.cN = 0;
                }
                v.cLast = tc;
            }
            v.cPrev = x1;
        }
        const double d = o - v.dx + (1 - 2 * BA_PI * 12 / sr) * v.dy; v.dx = o; v.dy = d;
        double y = d * G;
        if (! air)   // trial 83: the lip instruments' de-harsh (a split-band tamer at 2.4 kHz), then a soft ceiling
        {
            const double hp = (y - (tmK + tmG) * v.tm1 - v.tm2) * tmH, bp = tmG * hp + v.tm1; v.tm1 = tmG * hp + bp; const double lp = tmG * bp + v.tm2; v.tm2 = tmG * bp + lp;
            const double ah = hp < 0 ? -hp : hp, aa = y < 0 ? -y : y; v.tmEh += (ah - v.tmEh) * (ah > v.tmEh ? tmA : tmR); v.tmEa += (aa - v.tmEa) * (aa > v.tmEa ? tmA : tmR);
            const double thr = 0.45 * v.tmEa + 1e-7; double tg = v.tmEh > thr ? thr / v.tmEh : 1; if (tg < 0.2) tg = 0.2;
            y = lp + tmK * std::sqrt (tg) * bp + tg * hp; const double ay2 = y < 0 ? -y : y;
            if (ay2 > 0.6) { const double ex2 = (ay2 - 0.6) / 0.4; y = (y < 0 ? -1 : 1) * (0.6 + 0.4 * ex2 / (1 + ex2)); }
            if (! (v.tm1 == v.tm1) || ! (v.tm2 == v.tm2)) { v.tm1 = 0; v.tm2 = 0; v.tmEh = 0; v.tmEa = 0; }
        }
        if (P.glue > 0) { const double gk = 1 + 4 * P.glue, u = y * gk, sg = u / (1 + (u < 0 ? -u : u)); y += P.glue * (sg * 1.6 / gk - y); }   // trial 86: GLUE
        if (v.fade > 0) { v.gainNow -= v.gainNow * v.fade; y *= v.gainNow; }
        L[off + i] += y; R[off + i] += y;
        const double ay = d < 0 ? -d : d; if (ay > peak) peak = ay;
    }
    v.vrng = rg;
    v.B = baZ (v.B); v.lp = baZ (v.lp); v.nl = baZ (v.nl); v.y1 = baZ (v.y1); v.y2 = baZ (v.y2); v.pb = baZ (v.pb); v.rx = baZ (v.rx); v.dx = baZ (v.dx); v.dy = baZ (v.dy);
    v.fa1 = baZ (v.fa1); v.fa2 = baZ (v.fa2); v.fb1 = baZ (v.fb1); v.fb2 = baZ (v.fb2); v.c1 = baZ (v.c1); v.c2 = baZ (v.c2); v.bpe = baZ (v.bpe);
    for (int k = 0; k < nb; ++k) { v.re[(size_t) k] = baZ (v.re[(size_t) k]); v.im[(size_t) k] = baZ (v.im[(size_t) k]); }
    if ((! v.held && ! v.sustained && v.B < 2e-3 && peak < 2e-4) || (v.fade > 0 && v.gainNow < 1e-3)) { v.active = false; v.fade = 0; v.started = false; }
}

// BREATH PHRASES (trial 59): elements-dsp.js's BM block. The syllable at this sample: its stroke on the breath (a cut held then
// reopened, a surge, a flutter, a sniff and push), its loudness, a toot, a bend, the voice, and the vowel (the didgeridoo's
// formants; elsewhere the breath's colour). With the phrase off nothing here runs.
namespace
{
constexpr double BP_F[8][2] = { { 300, 870 }, { 500, 900 }, { 570, 840 }, { 340, 900 }, { 730, 1090 }, { 530, 1840 }, { 350, 2000 }, { 270, 2290 } };
constexpr double BP_ST[10][6] = { { 0, 0, 0, 0, 0, -1 }, { 0.95, 0.012, 0.004, 0.12, 0.03, -1 }, { 0.8, 0.02, 0.01, 0.06, 0.04, -1 }, { 1, 0.03, 0.008, 0.28, 0.06, -1 },
    { 0.85, 0.035, 0.014, 0.16, 0.07, -1 }, { 0.3, 0.008, 0.006, 0.5, 0.09, -1 }, { 0.2, 0.01, 0.008, 0.3, 0.11, -1 }, { 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 7 }, { 0, 0, 0, 0, 0, -1 } };
inline double bpHash (int i, double c, uint32_t salt)
{
    uint32_t u = ((uint32_t) (i + 1) * 0x9e3779b1u) ^ ((uint32_t) (int64_t) (c + 7) * 0x85ebca6bu) ^ salt;
    u = rngStep (rngStep (u)); return u / 4294967296.0;
}
}
double Core::bpHum (Voice& v)
{
    if (! (v.hum > 0)) return 1;
    v.hph += v.hw; if (v.hph > BA_PI) v.hph -= BA_TAU; return 1 + v.hum * baSin (v.hph);
}
void Core::mouthControl (Voice& v, const Instrument& I)
{
    const auto& A = I.ba;
    if (! P.mouth || P.mN == 0) return;
    const double dt = 32 / sr; const bool air = A.kind == 0;
    const double beat = mBeat + (double) (v.gT - mG0) * mInc, cyc = std::floor (beat / P.mCycle), c = beat - cyc * P.mCycle;
    int idx = -1;
    for (int i = 0; i < P.mN; ++i) if (P.mPos[(size_t) i] + bpHash (i, cyc, 0x51) * P.human * 0.035 <= c) idx = i;
    if (P.human > 0)   // trial 84: the groove on HUMAN (a drifting push / pull over two cycles, weak syllables leaning, late after a breath)
    {
        const double H = P.human, seg = std::floor (cyc / 2), d0 = bpHash (0, seg, 0x61) * 2 - 1, d1 = bpHash (0, seg + 1, 0x61) * 2 - 1; const int ci = (int) (int64_t) cyc;
        const double lean = ((ci >> 1) & 1) ? 1 : -1; idx = -1;
        for (int i = 0; i < P.mN; ++i)
        {
            const size_t k = (size_t) i; double fr = ((ci & 1) + P.mPos[k] / P.mCycle) * 0.5; fr = fr * fr * (3 - 2 * fr);
            const bool weak = P.mVel[k] < 0.85, pb = i > 0 && (((P.mCode[k - 1] / 90) % 128) & 4);
            const double off2 = H * (0.1 * (d0 + (d1 - d0) * fr) + (weak ? 0.06 * lean : 0) + 0.03 * (bpHash (i, cyc, 0x51) - 0.5)) + (pb ? 0.05 * H : 0);
            if (P.mPos[k] + off2 <= c) idx = i;
        }
    }
    if (idx >= 0 && (idx != v.pI || cyc != v.pCyc))
    {
        const size_t k = (size_t) idx; const int code = P.mCode[k], st = code % 10, vo = (code / 10) % 9, fl = (code / 90) % 128;
        v.pK = st; v.pT = 0; v.pDur = P.mDur[k] * 60 / P.bpm; v.pFl = fl; v.pV = P.mVel[k]; v.pGl = P.mGl[k]; v.pBT = P.mBend[k];
        if (v.pFl & 4) { const double now = (double) v.gT / sr; if (v.brHas && now >= v.brT && now - v.brT < 1.6) v.pFl = (v.pFl & ~4) | 128; else { v.brT = now; v.brHas = true; } }   // trial 83: breaths too close: no breath left
        v.pG = (0.25 + 0.85 * v.pV) * (1 + (bpHash (idx, cyc, 0xa7) * 2 - 1) * 0.3 * P.human);
        v.pVr = P.mVox[k] > -90 ? baExp2 (P.mVox[k] / 12) : 0;
        const int from = (int) BP_ST[st][5];
        if (from >= 0) { v.f1c = BP_F[from][0]; v.f2c = BP_F[from][1]; }
        if (vo > 0) { v.f1T = BP_F[vo - 1][0]; v.f2T = BP_F[vo - 1][1]; }
        v.pTr = (fl & 2) && v.reg < A.reg1 ? v.reg + 1 : 0;
        if (P.human > 0)   // trial 84: per syllable: strong / weak alternation, a slow swell, ghosted weak syllables, the vowel a little off
        {
            const double H = P.human; const bool strong = v.pV >= 0.85; const double alt = ((idx + (int) (int64_t) cyc) & 1) ? 1 : -1;
            v.pG *= (1 + H * (strong ? 0.4 : 0.16) * alt) * (1 + H * 0.25 * baSin (BA_TAU * cyc / 3.7));
            if (! strong && ! (v.pFl & 132) && bpHash (idx, cyc, 0xd3) > 1 - 0.3 * H) { v.pV = 0.3; v.pG *= 0.5; }
            if (vo > 0) { v.f1T *= 1 + H * 0.1 * (bpHash (idx, cyc, 0xb9) - 0.5); v.f2T *= 1 + H * 0.12 * (bpHash (idx, cyc, 0xc1) - 0.5); }
        }
    }
    if (idx != v.pI || cyc != v.pCyc) { v.pI = idx; v.pCyc = cyc; }
    const double T0 = air ? v.per0 / sr : 2 * v.per0 / sr, kf = T0 / 0.008 < 1 ? 1 : T0 / 0.008 > 3 ? 3 : T0 / 0.008;
    const double* S = BP_ST[v.pK]; const double t = v.pT, h1 = S[1] * kf, h2 = S[2] * kf, dep = S[0] * (v.pV < 0.5 ? 0.5 + v.pV : 1) * (air ? 1 : 0.75);
    double m = 1;
    if (S[0] > 0) m = t < h1 ? 1 - dep : 1 - dep * baExp (-(t - h1) / h2);
    if (S[3] > 0 && t >= h1) m += S[3] * v.pG * baExp (-(t - h1) / (S[4] * kf));
    if (v.pK == 9 && t < v.pDur) { v.fph += dt * 28; v.fph -= std::floor (v.fph); m *= 1 - ((v.pFl & 64) ? 0.85 : 0.55) * (0.5 - 0.5 * baCos (BA_TAU * v.fph)); }
    double rise = 0;
    if (v.pFl & 4) { const double s0 = 0.55 * v.pDur; if (t >= s0 && t < s0 + 0.045) m *= 0.45; else if (t >= s0 + 0.045) { const double e = baExp (-(t - s0 - 0.045) / 0.1); m += 0.2 * e; rise = 0.4 * e; } }
    if (v.pFl & 128) { const double s0 = 0.55 * v.pDur; if (t >= s0) rise = 0.4 * baExp (-(t - s0) / 0.1); }   // trial 83: only the cheeks
    if ((v.pFl & 16) && t < v.pDur) m = 0.02;
    m *= 1 + (v.pG - 1) * (t < v.pDur ? 1 : baExp (-(t - v.pDur) / 0.05));
    v.Bm += (m - v.Bm) * (1 - baExp (-dt / (m < v.Bm ? 0.0025 : 0.005)));
    v.pT = t + dt;
    if (v.pTr > 0 && t < v.pDur) { const double th = A.up[v.pTr - 1 - A.reg0] * baExp2 ((P.overblow - 0.5) * 1.5) * 1.04; if (v.Bt > 0 && v.Bt < th) v.Bt = th; }
    v.pB += ((t < v.pDur ? v.pBT : 0) + rise - v.pB) * (1 - baExp (-dt / 0.12));
    const double vt = (v.pFl & 1) && t < v.pDur ? ((v.pFl & 32) ? 0.9 : 0.55) * v.pG : 0; v.vox += (vt - v.vox) * (1 - baExp (-dt / (vt > v.vox ? 0.015 : 0.04)));
    const double ga = 1 - baExp (-dt / v.pGl); v.f1c += (v.f1T - v.f1c) * ga; v.f2c += (v.f2T - v.f2c) * ga;
    const double br = (v.f2c - 870) / 1420, col = br < 0 ? 0 : br > 1 ? 1 : br;
    if (air)
    {
        v.hum = 0.35 * v.vox; double fh = (v.fs * 0.5 < 80 ? 80 : v.fs * 0.5 > 300 ? 300 : v.fs * 0.5) * (v.pVr > 0 ? v.pVr : 1); if (fh > 600) fh = 600; v.hw = BA_TAU * fh / sr;
        v.bias += (col - 0.45) * 0.25;
    }
    else { if (v.vox > v.growl) v.growl = v.vox; if (v.pVr > 0) v.gw = v.gw / 1.5 * v.pVr; }
    v.an = 1 - baExp (-BA_TAU * A.airLp * baExp2 ((col - 0.5) * 2) / sr);
    if (A.mouth)
    {
        const bool hq = (v.pFl & 8) && t < v.pDur; const double F1 = v.f1c, F2 = v.f2c + (hq ? 400 * (1 - baExp (-t / 0.04)) : 0);
        const double g1 = baTan (BA_PI * F1 / sr), g2 = baTan (BA_PI * (F2 < 0.45 * sr ? F2 : 0.45 * sr) / sr), k1 = 1.0 / 5, k2 = hq ? 1.0 / 28 : 1.0 / 8;
        v.fA1 = 1 / (1 + g1 * (g1 + k1)); v.fA2 = g1 * v.fA1; v.fA3 = g1 * v.fA2; v.fB1 = 1 / (1 + g2 * (g2 + k2)); v.fB2 = g2 * v.fB1; v.fB3 = g2 * v.fB2;
        if (hq) { const double k2b = 1.0 / 12; v.fB1 = 1 / (1 + g2 * (g2 + k2b)); v.fB2 = g2 * v.fB1; v.fB3 = g2 * v.fB2; }   // trial 83
    }
}

// ---------------- trials 85-89: the control chain round the core ----------------
// the page wraps baControl: MACROS (88) -> LANES (87) -> TONGUE ON THE PHRASE (89) -> CHAMBER controls (86) -> TRACT (85) -> the core with its mouth (59)
void Core::baControl (Voice& v, const Instrument& I)
{
    double* k[9] = { &P.human, &P.pgFeel, &P.tongue, &P.glottis, &P.pgMouth, &P.force, &P.air, &P.growl, &P.tension };
    static constexpr int PL_MI[9] = { 1, 1, 2, 2, 2, 3, 3, 4, 4 }; static constexpr double PL_R[9] = { 0.8, 0.8, 0.8, 0.8, 0.8, 0.6, 0.8, 1.0, 0.4 };
    const double M[6] = { P.mPulse, P.mFeel, P.mChamber, P.mBreath, P.mVoice, P.mSpace };
    bool on = false; for (int i = 1; i < 5; ++i) if (M[i] != 0.5) { on = true; break; }
    if (! on) { baControlEl (v, I); return; }
    double S[9];
    for (int i = 0; i < 9; ++i) { const double b = *k[i]; S[i] = b; const double m = M[PL_MI[i]]; if (m == 0.5) continue; const double x = b + (m - 0.5) * PL_R[i]; *k[i] = x < 0 ? 0 : x > 1 ? 1 : x; }
    baControlEl (v, I);
    for (int i = 0; i < 9; ++i) *k[i] = S[i];
}

void Core::baControlEl (Voice& v, const Instrument& I)
{
    bool on = false; for (int c = 0; c < 7; ++c) if (elM[(size_t) c] != 0) { on = true; break; }
    const bool nudge = elGA > 0.01 && P.pgMouth > 0;
    if (! on && ! nudge) { baControlIn (v, I); return; }
    double* k[7] = { &P.force, &P.vowel, &P.air, &P.growl, &P.tongue, &P.glottis, &P.tension };
    for (int c = 0; c < 7; ++c)
    {
        const double b = *k[c]; elSv[(size_t) c] = b; double x = b + elM[(size_t) c];
        if (nudge && c == 4) x += P.pgMouth * 0.5 * (elGv - 0.5);   // the pulse lifts the tongue (brighter), the trough lowers it
        if (nudge && c == 2) x += P.pgMouth * 0.4 * (1 - elGv);     // and the troughs breathe
        *k[c] = x < 0 ? 0 : x > 1 ? 1 : x;
    }
    baControlIn (v, I);
    for (int c = 0; c < 7; ++c) *k[c] = elSv[(size_t) c];
}

void Core::baControlIn (Voice& v, const Instrument& I)
{
    baControl0 (v, I);   // the core, ending with the phrase's mouth
    tractControl (v, I);
    chamberControl (v, I);
    tonguePhrase (v, I);
}

// TRACT (trial 85): the didgeridoo's mouth as a Kelly-Lochbaum tube shaped by the vowel (or the phrase), the tongue's strokes and the cheeks
void Core::tractControl (Voice& v, const Instrument& I)
{
    const auto& A = I.ba;
    if (! (P.tract && A.kind == 1 && A.mouth)) { v.wgOn = false; return; }
    int N = (int) std::floor (0.17 * sr / 343 + 0.5); N = N < 8 ? 8 : N > WG_MAX ? WG_MAX : N;
    if (! v.wgOn || v.wgN != N || ! (v.wgPm == v.wgPm))
    {
        for (auto& a : v.wgFw) a.fill (0); for (auto& a : v.wgBw) a.fill (0); v.wgR.fill (0);
        v.wgN = N; v.wgPm = 0; v.wgGl = 0; v.wgDl = 0; v.wgD2 = 0; v.wgD3 = 0; v.wgOut = 0; v.wgOn = true;
    }
    const bool ph = P.mouth && P.mN > 0; const double t = v.pT;
    double F1, F2; bool hq = false;
    if (ph) { hq = (v.pFl & 8) && t < v.pDur; F1 = v.f1c; F2 = v.f2c + (hq ? 400 * (1 - baExp (-t / 0.04)) : 0); }
    else
    {
        const double x = P.vowel * 4; const int i0 = std::floor (x) > 3 ? 3 : (int) std::floor (x); const double fr = x - i0;
        F1 = WG_F[i0][0] + fr * (WG_F[i0 + 1][0] - WG_F[i0][0]); F2 = WG_F[i0][1] + fr * (WG_F[i0 + 1][1] - WG_F[i0][1]);
    }
    if (P.tongue != 0.5) F2 *= baExp2 ((P.tongue - 0.5) * 1.2);   // trial 86: TONGUE moves F2
    double ws = 0; auto& W = v.wgW;
    for (int k = 0; k < 5; ++k) { const double d1 = (F1 - WG_F[k][0]) / 180, d2 = (F2 - WG_F[k][1]) / 380; double w = 1 / (d1 * d1 + d2 * d2 + 0.03); w *= w; W[(size_t) k] = w; ws += w; }
    double cA = 0, sq = 0; int cAt = -1;
    if (ph && v.pK > 0)
    {
        const int k = v.pK; const double* S = BP_ST[k];
        if (k <= 4 || k == 9)
        {
            const double T0 = 2 * v.per0 / sr, kf = T0 / 0.008 < 1 ? 1 : T0 / 0.008 > 3 ? 3 : T0 / 0.008, h1 = S[1] * kf, h2 = S[2] * kf;
            cA = k == 9 ? (t < v.pDur ? 0.5 - 0.5 * baCos (BA_TAU * v.fph) : 0) : t < h1 ? 1 : baExp (-(t - h1) / h2);
            cA *= v.pV < 0.5 ? 0.5 + v.pV : 1; cAt = k <= 2 || k == 9 ? 8 : 5;
        }
    }
    if (ph && (v.pFl & 132)) { const double s0 = 0.55 * v.pDur + ((v.pFl & 4) ? 0.045 : 0); if (t >= s0) sq = 0.4 * baExp (-(t - s0) / 0.1); }
    sq *= 2 * P.cheek;   // trial 86: CHEEK
    double aPrev = 0;
    for (int i = 0; i < N; ++i)
    {
        const double pos = i * 11.0 / (N - 1); const int j = std::floor (pos) > 10 ? 10 : (int) std::floor (pos); const double fr = pos - j;
        double a = 0; for (int k = 0; k < 5; ++k) a += W[(size_t) k] * (WG_V[k][j] + fr * (WG_V[k][j + 1] - WG_V[k][j]));
        a /= ws;
        if (cAt >= 0 && pos > cAt - 0.75 && pos < cAt + 1.75) a = a * (1 - cA) + 0.05 * cA;
        if (pos > 9.5 && a < 3) a = 3;
        if (sq > 0 && pos >= 6) a *= 1 - sq;
        if (a < 0.02) a = 0.02;
        if (i > 0) { const double rt = (aPrev - a) / (aPrev + a); v.wgR[(size_t) i - 1] += (rt - v.wgR[(size_t) i - 1]) * 0.5; }
        aPrev = a;
    }
    {
        const double fc = WG_BELL * baExp2 ((P.material - 0.5) * 2); const int Lb = (int) v.bb.size(); v.a = 1 - baExp (-BA_TAU * fc / sr); const double fq = v.fs < 0.45 * sr ? v.fs : 0.45 * sr;
        double D = v.per0 * (1 + v.cf) - baLpDelay (v.a, BA_TAU * fq / sr); if (D < 3) D = 3; else if (D > Lb - 6) D = Lb - 6; v.Dt = D;
    }
    const double zt = A.Z * WG_MZ * WG_AB / aPrev; v.wgZm += (zt - v.wgZm) * 0.5;
    const double gq = P.glottis; v.wgRg = hq ? 0.95 : gq < 0.5 ? 0.3 + gq : 0.8 + 0.3 * (gq - 0.5); if (hq && gq > 0.5) v.wgRg = 0.95 + 0.08 * (gq - 0.5);   // trial 86: GLOTTIS
    v.wgGc = 1 - baExp (-BA_TAU * 30 / sr); v.wgDc = 1 - baExp (-BA_TAU * 250 / sr);
}

// THE CHAMBER, the player's controls (trial 86): TENSION, TONGUE (two-formant mouth), FLARE, VOICE interval
void Core::chamberControl (Voice& v, const Instrument& I)
{
    const auto& A = I.ba;
    if (A.kind != 1) return;
    static constexpr double C2_VI[4] = { 1.5, 2, 2.52, 3 };
    const int r = v.reg > 0 ? v.reg : 1; const double f1 = v.fs / (2 * r - 1);
    double fsd = v.fs; bool re = false;
    if (P.flare > 0 && r >= 2) { fsd = f1 * (1 + (2 * r - 2) * (1 - 0.2 * P.flare)); re = true; }
    if (re)
    {
        v.fs = fsd; v.Ts = sr / fsd;
        const double gk = baTan (BA_PI * (fsd < 0.45 * sr ? fsd : 0.45 * sr) / sr); v.ta1 = 1 / (1 + gk * (gk + 0.2)); v.ta2 = gk * v.ta1; v.ta3 = gk * v.ta2;
    }
    if (re || P.tension != 0.5)
    {
        const double fl = fsd * A.lipR * baExp2 ((P.position - 0.5) * 0.4) * baExp2 ((P.tension - 0.5) * 0.12), wl = BA_TAU * fl / sr, Rl = baExp (-BA_PI * fl / (A.Q * sr));
        v.lb1 = 2 * Rl * baCos (wl); v.lb2 = Rl * Rl; v.gk = (1 - v.lb1 + v.lb2) * A.k;
    }
    if (P.vInt > 0) v.gw *= C2_VI[P.vInt] / 1.5;
    if (A.mouth && ! v.wgOn && P.tongue != 0.5 && ! (P.mouth && P.mN > 0))
    {
        const double x = P.vowel * 4; const int i0 = std::floor (x) > 3 ? 3 : (int) std::floor (x); const double fr = x - i0;
        const double F2 = (BA_VOWELS[i0][1] + fr * (BA_VOWELS[i0 + 1][1] - BA_VOWELS[i0][1])) * baExp2 ((P.tongue - 0.5) * 1.2), g2 = baTan (BA_PI * (F2 < 0.45 * sr ? F2 : 0.45 * sr) / sr), k2 = 1.0 / 8;
        v.fB1 = 1 / (1 + g2 * (g2 + k2)); v.fB2 = g2 * v.fB1; v.fB3 = g2 * v.fB2;
    }
}

// TONGUE ON THE PHRASE (trial 89)
void Core::tonguePhrase (Voice& v, const Instrument& I)
{
    const auto& A = I.ba;
    if (! A.mouth || v.wgOn || P.tongue == 0.5 || ! (P.mouth && P.mN > 0)) return;
    const double t = v.pT; const bool hq = (v.pFl & 8) && t < v.pDur; const double F2 = (v.f2c + (hq ? 400 * (1 - baExp (-t / 0.04)) : 0)) * baExp2 ((P.tongue - 0.5) * 1.2);
    const double g2 = baTan (BA_PI * (F2 < 0.45 * sr ? F2 : 0.45 * sr) / sr), k2 = hq ? 1.0 / 12 : 1.0 / 8;
    v.fB1 = 1 / (1 + g2 * (g2 + k2)); v.fB2 = g2 * v.fB1; v.fB3 = g2 * v.fB2;
}

// ---------------- LANES PLAY ELEMENTS (trial 87) ----------------
namespace
{
inline double elH (uint32_t k, uint32_t s) { uint32_t x = (k ^ s) * 0x9e3779b1u; x ^= x >> 15; x *= 0x85ebca6bu; x ^= x >> 13; return (x >> 8) / 16777216.0; }
}
void Core::elIn (const float* const* li, int nch, int n)
{
    if (li == nullptr || nch < 8) { elM.fill (0); return; }
    for (int c = 0; c < 7; ++c) elM[(size_t) c] = li[c] != nullptr && n > 0 ? (double) li[c][0] : 0;
    double mn = 0; if (li[7] != nullptr) for (int i = 0; i < n; ++i) if (li[7][i] < mn) mn = li[7][i];
    elGA = mn < -0.001 ? 1 : elGA * 0.98;
}
void Core::elGate (float* L, float* R, int n, float* gch)
{
    // THE MACROS (trial 88): PULSE scales the gate's depth
    { const double m = P.mPulse; if (m != 0.5 && gch != nullptr) { const double k = 2 * m; for (int i = 0; i < n; ++i) { const double x = gch[i] * k; gch[i] = (float) (x < -1 ? -1 : x); } } }
    if (elGA < 0.001) { elG = 1; elGv = 1; return; }
    const double fe = P.pgFeel, k1 = 1 - baExp (-1 / (0.001 * sr));
    double sum = 0, g = elG;
    for (int i = 0; i < n; ++i)
    {
        const double x = 1 + (double) gch[i];
        elRB[(size_t) elW] = (float) x; const int w = elW; elW = (w + 1) & 4095;
        if (x < elMin) elMin = x;
        if (! elUp && x > 0.5 + 0.5 * elMin + 0.02)
        {
            elUp = true; ++elK; elTr = elMin;
            elDl = fe > 0 ? (int) std::floor (fe * sr * 0.018 * elH ((uint32_t) elK, 0x51) + 0.5) : 0;
            elSk = fe > 0 && elH ((uint32_t) elK, 0xa7) < fe * 0.12;
        }
        else if (elUp && x < 0.5 + 0.5 * elMin - 0.02) { elUp = false; elMin = x; }
        double y = elRB[(size_t) ((w - elDl) & 4095)];
        if (elSk && elUp) y = elTr;
        g += (y - g) * k1; sum += g;
        L[i] = (float) (L[i] * g); if (R != L) R[i] = (float) (R[i] * g);
    }
    elMin += (1 - elMin) * 0.0005 * n;
    elG = g; elGv = sum / n;
}

// DUO (trial 87): each layer its own legato line
void Core::baOn (uint64_t id, int note, double vel)
{
    if (! P.duo) { baOn0 (id, note, vel); return; }
    const auto& I = instruments()[(size_t) P.inst]; const double v01 = clampd (vel / 127, 0, 1); const int ln = curLine;
    int k = 0; for (int i = 0; i < elN; ++i) if (elIds[(size_t) i] != id) { elIds[(size_t) k] = elIds[(size_t) i]; elNotes[(size_t) k] = elNotes[(size_t) i]; elLns[(size_t) k] = elLns[(size_t) i]; elInst[(size_t) k] = elInst[(size_t) i]; ++k; }
    elN = k;
    if (elN >= 16) { for (int i = 1; i < 16; ++i) { elIds[(size_t) i - 1] = elIds[(size_t) i]; elNotes[(size_t) i - 1] = elNotes[(size_t) i]; elLns[(size_t) i - 1] = elLns[(size_t) i]; elInst[(size_t) i - 1] = elInst[(size_t) i]; } elN = 15; }
    elIds[(size_t) elN] = id; elNotes[(size_t) elN] = note; elLns[(size_t) elN] = ln; elInst[(size_t) elN] = P.inst; ++elN;
    Voice* vp = nullptr; for (auto& x : voices) if (x.active && x.ba && ! (x.fade > 0) && x.inst == P.inst && x.elLn == ln) { vp = &x; break; }
    const bool legato = vp && vp->held;
    if (! vp) { vp = alloc(); baInit (*vp, I); }
    Voice& v = *vp;
    v.elLn = ln; v.id = id; v.note = note; v.age = ++ageCount; v.inst = P.inst; v.active = true; v.fade = 0; v.gainNow = 1; v.sustained = false;
    const int e = P.excite; v.excite = e == Strike || e == Flam || e == Scrape ? Blow : e == Roll ? Pulse : e == Rub ? Swell : e == Breathe ? Sigh : e;
    v.semiT = baSemi (I, note, v);
    if (! v.started) v.semi = v.semiT;
    if (! legato) { v.vel = v01; v.gT = 0; v.tongue = 1; v.pph = 0; v.started = true; }
    v.held = true;
}
bool Core::baOff (uint64_t id)
{
    if (! P.duo) return baOff0 (id);
    int at = -1; for (int i = 0; i < elN; ++i) if (elIds[(size_t) i] == id) { at = i; break; }
    if (at >= 0) { for (int i = at + 1; i < elN; ++i) { elIds[(size_t) i - 1] = elIds[(size_t) i]; elNotes[(size_t) i - 1] = elNotes[(size_t) i]; elLns[(size_t) i - 1] = elLns[(size_t) i]; elInst[(size_t) i - 1] = elInst[(size_t) i]; } --elN; elIds[(size_t) elN] = 0; elInst[(size_t) elN] = -1; }
    bool any = false;
    for (auto& v : voices)
    {
        if (! (v.active && v.ba && v.held && v.id == id)) continue;
        any = true;
        int j = elN - 1; while (j >= 0 && (elInst[(size_t) j] != v.inst || elLns[(size_t) j] != v.elLn)) --j;
        if (j >= 0) { v.id = elIds[(size_t) j]; v.note = elNotes[(size_t) j]; v.semiT = baSemi (instruments()[(size_t) v.inst], v.note, v); }
        else if (sustainOn) v.sustained = true; else release (v);
    }
    return at >= 0 || any || baOff0 (id);
}
} // namespace mosaic::elements
