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

void Core::baOn (uint64_t id, int note, double vel)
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

bool Core::baOff (uint64_t id)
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

void Core::baControl (Voice& v, const Instrument& I)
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
            const double yl = v.lb1 * v.y1 - v.lb2 * v.y2 + v.gk * (pm2 - v.pb); v.y2 = v.y1; v.y1 = yl;
            double h = A.h0 + yl; if (h < 0) h = 0; else if (h > 1) h = 1;
            const double q = pm2 - pr, zh = A.Z * h, su = (-zh + std::sqrt (zh * zh + 4 * (q >= 0 ? q : -q))) / 2;
            v.pb = pr + A.Z * (q >= 0 ? h * su : -h * su);
            v.lp += v.a * (v.pb - v.lp); bb[(size_t) wi] = -v.g * v.lp;
            s = v.pb;
            v.rx += (s - v.rx) * v.hr; o = (s - v.rx) * 2 + 0.25 * s;
            if (A.mouth)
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
    if (idx >= 0 && (idx != v.pI || cyc != v.pCyc))
    {
        const size_t k = (size_t) idx; const int code = P.mCode[k], st = code % 10, vo = (code / 10) % 9, fl = (code / 90) % 128;
        v.pK = st; v.pT = 0; v.pDur = P.mDur[k] * 60 / P.bpm; v.pFl = fl; v.pV = P.mVel[k]; v.pGl = P.mGl[k]; v.pBT = P.mBend[k];
        v.pG = (0.25 + 0.85 * v.pV) * (1 + (bpHash (idx, cyc, 0xa7) * 2 - 1) * 0.3 * P.human);
        v.pVr = P.mVox[k] > -90 ? baExp2 (P.mVox[k] / 12) : 0;
        const int from = (int) BP_ST[st][5];
        if (from >= 0) { v.f1c = BP_F[from][0]; v.f2c = BP_F[from][1]; }
        if (vo > 0) { v.f1T = BP_F[vo - 1][0]; v.f2T = BP_F[vo - 1][1]; }
        v.pTr = (fl & 2) && v.reg < A.reg1 ? v.reg + 1 : 0;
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
    }
}
} // namespace mosaic::elements
