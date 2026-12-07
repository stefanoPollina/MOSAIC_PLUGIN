// RESONANT ELEMENTS engine: elements-dsp.js (RECore) line for line. Keep the arithmetic order as the page has it.
#include "ElementsCore.h"
#include <algorithm>
#include <cmath>

namespace mosaic::elements
{
namespace
{
constexpr double TAU = 2 * 3.14159265358979323846;
inline double clampd (double v, double a, double b) { return v < a ? a : v > b ? b : v; }
inline uint32_t rngStep (uint32_t s) { return s * 1664525u + 1013904223u; }
inline double jsRound (double x) { return std::floor (x + 0.5); }   // Math.round
inline bool has (double v) { return ! std::isnan (v); }
inline double soft (double x) { const double a = x < 0 ? -x : x; if (a <= 0.7) return x; const double u = (a - 0.7) / 0.3, y = 0.7 + 0.3 * u / (1 + u); return x < 0 ? -y : y; }
}

int instrumentIndex (const std::string& id)
{
    const auto& t = instruments();
    for (size_t i = 0; i < t.size(); ++i) if (t[i].id == id) return (int) i;
    return -1;
}

Core::Core (double sampleRate, uint32_t seed) : sr (sampleRate), rng (seed ? seed : 1) {}

int Core::activeVoices() const { int n = 0; for (const auto& v : voices) if (v.active) ++n; return n; }

Core::Voice* Core::alloc()
{
    int count = 0; Voice* oldest = nullptr;
    for (auto& v : voices) if (v.active && ! (v.fade > 0)) { ++count; if (! oldest || v.age < oldest->age) oldest = &v; }
    if (count >= P.voices && oldest) oldest->fade = 1 - std::exp (-1 / (0.005 * sr));
    for (auto& v : voices) if (! v.active) return &v;
    Voice* any = nullptr; for (auto& v : voices) if (v.fade > 0 && (! any || v.age < any->age)) any = &v;
    return any ? any : oldest;
}

void Core::noteOn (uint64_t id, int note, double vel)
{
    const auto& I = instruments()[(size_t) P.inst];
    const double v01 = clampd (vel / 127, 0, 1);
    Voice* vp = nullptr;
    for (auto& x : voices) if (x.active && ! (x.fade > 0) && x.note == note && x.inst == P.inst && x.excite == P.excite) { vp = &x; break; }
    const bool fresh = ! vp;
    if (fresh) vp = alloc();
    Voice& v = *vp;
    v.id = id; v.note = note; v.age = ++ageCount; v.held = true; v.sustained = false; v.inst = P.inst; v.excite = P.excite;
    v.vrng = rngStep (rng ^ (uint32_t) ((uint32_t) (note + 1) * 0x9e3779b1u)); rng = rngStep (rng);
    const double force = P.force, hard = clampd (force * (0.55 + 0.45 * v01) + (P.material - 0.5) * 0.3, 0, 1);
    const double amp = I.gain * (0.15 + 0.85 * force) * std::pow (0.2 + 0.8 * v01, 1.3);
    const double sizeOct = (0.5 - P.size) * 2 * I.sizeSemis / 12;
    const double fNote = 440 * std::pow (2.0, (note + I.transpose - 69) / 12 + sizeOct);
    const double tune = fNote / (440 * std::pow (2.0, (60.0 - 69) / 12));
    const double tMul = std::pow (2.0, (P.decay - 0.5) * 4) * std::pow (2.0, (P.size - 0.5) * 2 * I.sizeDecay);
    const double slope = I.slope0 + (I.slope1 - I.slope0) * P.material;
    const double stretch = 1 + I.stretch * (P.material - 0.5) * 2;
    const int ex = P.excite; const bool isParticles = I.core == 2;
    const Excite* X = ex == 1 ? &I.rub : ex == 2 ? &I.breathe : nullptr;
    if (fresh)
    {
        int n = 0;
        for (size_t gi = 0; gi < I.groups.size(); ++gi)
        {
            if ((int) gi >= MAXG) break;
            const auto& g = I.groups[gi];
            const double f0 = g.noteBase ? fNote * g.mul : g.baseHz * std::pow (tune, g.follow);
            const double t1 = (has (g.t1) && g.t1 != 0 ? g.t1 : I.t1) * tMul;
            const double gExc = has (g.exc) ? g.exc : 1, gPan = g.pan;
            for (size_t k = 0; k < g.modes.size(); ++k)
            {
                const auto& m = g.modes[k];
                const double ratio = m.ratio > 1 ? std::pow (m.ratio, stretch) : m.ratio;
                const int pairs = m.split > 0 ? 2 : 1;
                for (int d = 0; d < pairs; ++d)
                {
                    if (n >= MAXM) break;
                    const double f = f0 * ratio + (d ? m.split * (0.5 + 0.5 * P.material) : 0.0);
                    if (f >= 0.45 * sr || f <= 10) continue;
                    const double T = clampd (t1 * m.tscale * std::pow (ratio, -slope) * (d ? 0.9 : 1.0), 0.005, 120);
                    const double R = std::exp (-6.907755278982137 / (T * sr)), w = TAU * f / sr;
                    v.R[n] = R; v.w[n] = w; v.c[n] = R * std::cos (w); v.s[n] = R * std::sin (w);
                    const double a = m.amp * (pairs == 2 ? (d ? 0.45 : 0.55) : 1.0) * gExc;
                    v.gi[n] = a;
                    const double tilt = X && has (X->tilt) && X->tilt != 0 ? std::pow (1.0 / (double) (k + 1), X->tilt) : 1.0;
                    v.gn[n] = a * std::sqrt (1 - R * R) * tilt * 40;
                    v.gb[n] = I.hasBloom && (int) k >= I.bloomFrom ? a * std::sqrt (1 - R * R) * 40 : 0;
                    const double pp = clampd (gPan + I.width * (std::fmod (n * 0.6180339887498949, 1.0) * 2 - 1) * (gPan != 0 ? 0.3 : 1.0), -1, 1);
                    v.pl[n] = std::sqrt (0.5 * (1 - pp)); v.pr[n] = std::sqrt (0.5 * (1 + pp));
                    v.grp[n] = (int) gi; v.re[n] = 0; v.im[n] = 0; ++n;
                }
            }
            v.ga[gi] = 1 - std::exp (-TAU * (2000 + 12000 * hard) / sr);
            v.gimp[gi] = 0; v.glp[gi] = 0;
        }
        v.n = n; v.ng = std::min ((int) I.groups.size(), MAXG);
        v.nlp = 0; v.nenv = 0; v.phc = 1; v.phs = 0; v.lfc = 1; v.lfs = 0; v.hlp1 = 0; v.hlp2 = 0; v.slp = 0;
    }
    v.amp = amp; v.active = true; v.fade = 0; v.gainNow = 1;
    const auto& G0 = I.groups[0];
    const double f1 = G0.noteBase ? fNote * G0.mul : G0.baseHz;
    const double contact = std::min (I.contact0 + (I.contact1 - I.contact0) * hard, (0.33 / f1) * (1 - 0.85 * hard));
    v.pulseN = (int) std::max (2.0, jsRound (contact * sr)); v.pulseI = 0; v.pulseAmp = amp * (ex == 0 && ! isParticles ? 1.0 : 0.0);
    v.pc = std::cos (TAU / v.pulseN); v.ps = std::sin (TAU / v.pulseN); v.pxr = 1; v.pxi = 0;
    v.pulse2 = I.hasDouble ? (int) jsRound (I.double0 * sr) : -1; v.pulse2Amp = I.hasDouble ? I.double1 : 0;
    v.strikeNoise = I.strikeNoise;
    v.noiseOn = X && ! isParticles; v.nTarget = v.noiseOn ? 1 : 0;
    if (X && ! isParticles)
    {
        v.nAtk = 1 - std::exp (-1 / (X->attack * sr)); v.nRel = 1 - std::exp (-1 / (X->release * sr));
        v.nlpA = 1 - std::exp (-TAU * X->lp * (0.6 + 0.8 * P.material) / sr); v.nGain = amp * X->gain * (0.4 + 0.6 * force);
        const double rot = ex == 1 ? X->rot : 1 / X->period;
        v.rotDepth = ex == 1 ? X->rotDepth : X->depth; v.rc = std::cos (TAU * rot / sr); v.rs = std::sin (TAU * rot / sr);
        v.air = ex == 2 ? (has (X->air) ? X->air : 0) * amp : 0;
    }
    else { v.nGain = 0; v.rotDepth = 0; v.rc = 1; v.rs = 0; v.air = 0; }
    if (I.hasBloom && ex == 0)
    {
        const double ta = I.bloomTa, td = I.bloomTd * std::pow (2.0, (P.size - 0.5)), tp = std::log (td / ta) * ta * td / (td - ta);
        v.b1 = 1; v.b2 = 1; v.bd1 = std::exp (-1 / (td * sr)); v.bd2 = std::exp (-1 / (ta * sr));
        v.bAmp = amp * I.bloomAmt * force * force / (std::exp (-tp / td) - std::exp (-tp / ta));
    }
    else { v.b1 = 0; v.b2 = 0; v.bd1 = 0; v.bd2 = 0; v.bAmp = 0; }
    if (I.hasGlide && ex == 0) { v.gl = I.glideAmt * force * (0.4 + 0.6 * v01); v.glN = std::min (I.glideModes, v.n); v.glDec = std::exp (-32 / (I.glideTau * sr)); v.glCount = 0; }
    else { v.gl = 0; v.glN = 0; }
    if (I.hasSlap && ex == 0) { v.slap = I.slapLevel * amp * (0.3 + 0.7 * hard) * 4; v.slapDec = std::exp (-1 / (I.slapDecay * sr)); v.slapA = 1 - std::exp (-TAU * I.slapHp / sr); }
    else { v.slap = 0; v.slapDec = 0; v.slapA = 0; }
    if (isParticles)
    {
        const double sz = std::pow (2.0, (P.size - 0.5) * 1.2);
        v.part = true; v.pRate = I.pRate * (0.2 + 0.8 * force) / sr; v.pBody = I.pBody; v.pAll = I.pAll;
        v.pAmp = amp; v.hiss = I.pHiss * amp; v.hA1 = 1 - std::exp (-TAU * I.pHissHp / sr); v.hA2 = 1 - std::exp (-TAU * I.pHissLp / sr);
        v.flutter = I.pFlutter; v.pFirst = ex == 0 && I.pAll;
        v.pMode = ex;
        if (ex == 0)
        {
            const double ta = I.pStrikeTa * sz, td = I.pStrikeTd * sz, tp = std::log (td / ta) * ta * td / (td - ta);
            v.g1 = 1; v.g2 = 1; v.gd1 = std::exp (-1 / (td * sr)); v.gd2 = std::exp (-1 / (ta * sr)); v.gNorm = 1 / (std::exp (-tp / td) - std::exp (-tp / ta));
        }
        else
        {
            const Excite& X2 = ex == 1 ? I.rub : I.breathe;
            const double g = has (X2.gain) && X2.gain != 0 ? X2.gain : 1;
            v.pAmp *= g; v.hiss *= g;
            v.g1 = 0; v.g2 = 0; v.nTarget = 1; v.nAtk = 1 - std::exp (-1 / (X2.attack * sr)); v.nRel = 1 - std::exp (-1 / (X2.release * sr));
            const double per = ex == 2 ? I.breathe.period * sz : 1 / 0.9;
            v.rc = std::cos (TAU / (per * sr)); v.rs = std::sin (TAU / (per * sr));
        }
        v.lc = std::cos (TAU * 0.37 / sr); v.ls = std::sin (TAU * 0.37 / sr);
    }
    else v.part = false;
}

void Core::noteOff (uint64_t id)
{
    for (auto& v : voices) if (v.active && v.id == id && v.held) { if (sustainOn) v.sustained = true; else release (v); }
}
void Core::sustain (bool on)
{
    sustainOn = on;
    if (! on) for (auto& v : voices) if (v.active && v.sustained) release (v);
}
void Core::panic() { for (auto& v : voices) v.active = false; }

void Core::render (float* L, float* R, int off, int n)
{
    for (int i = 0; i < n; ++i) { L[off + i] = 0; R[off + i] = 0; }
    for (auto& v : voices) if (v.active) renderVoice (v, L, R, off, n);
    const double g = P.level;
    for (int i = off; i < off + n; ++i) { L[i] = (float) soft ((double) L[i] * g); R[i] = (float) soft ((double) R[i] * g); }
}

void Core::renderVoice (Voice& v, float* L, float* R, int off, int n)
{
    const int N = v.n, G = v.ng;
    auto &re = v.re, &im = v.im, &c = v.c, &s = v.s, &gi = v.gi, &gn = v.gn, &gb = v.gb, &pl = v.pl, &pr = v.pr;
    auto& grp = v.grp; auto &gimp = v.gimp, &glp = v.glp, &ga = v.ga, &gx = v.gx;
    uint32_t r32 = v.vrng; double energy = 0; bool busy = false;
    for (int i = 0; i < n; ++i)
    {
        if (v.glN > 0)
        {
            if (v.glCount == 0)
            {
                const double m = 1 + v.gl;
                for (int k = 0; k < v.glN; ++k) { const double w = v.w[k] * m; c[k] = v.R[k] * std::cos (w); s[k] = v.R[k] * std::sin (w); }
                v.gl *= v.glDec;
                if (v.gl < 1e-5) { v.gl = 0; for (int k = 0; k < v.glN; ++k) { c[k] = v.R[k] * std::cos (v.w[k]); s[k] = v.R[k] * std::sin (v.w[k]); } v.glN = 0; }
            }
            v.glCount = (v.glCount + 1) & 31;
        }
        r32 = rngStep (r32); const double nz = r32 / 2147483648.0 - 1;
        double pulse = 0;
        if (v.pulseI < 0) v.pulseI++;
        else if (v.pulseI < v.pulseN)
        {
            const double shape = (1 - v.pxr) / v.pulseN;
            pulse = v.pulseAmp * shape * (1 + v.strikeNoise * nz * 4);
            const double xr = v.pxr * v.pc - v.pxi * v.ps; v.pxi = v.pxr * v.ps + v.pxi * v.pc; v.pxr = xr;
            v.pulseI++;
            if (v.pulseI == v.pulseN && v.pulse2 > 0) { v.pulseI = -v.pulse2; v.pulse2 = -1; v.pulseAmp *= v.pulse2Amp; v.pxr = 1; v.pxi = 0; }
        }
        double exN = 0, air = 0;
        if (v.nGain > 0)
        {
            v.nenv += (v.nTarget - v.nenv) * (v.nTarget > v.nenv ? v.nAtk : v.nRel);
            v.nlp += (nz - v.nlp) * v.nlpA;
            const double pr2 = v.phc * v.rc - v.phs * v.rs; v.phs = v.phc * v.rs + v.phs * v.rc; v.phc = pr2;
            const double mod = v.excite == 1 ? 1 + v.rotDepth * v.phs : 1 - v.rotDepth * (0.5 + 0.5 * v.phc);
            exN = v.nGain * v.nenv * v.nlp * mod;
            air = v.air * v.nenv * mod * (nz - v.nlp);
        }
        double bl = 0;
        if (v.bAmp > 0) { v.b1 *= v.bd1; v.b2 *= v.bd2; bl = v.bAmp * (v.b1 - v.b2) * nz; }
        double hiss = 0;
        if (v.part)
        {
            double dens;
            if (v.pMode == 0) { v.g1 *= v.gd1; v.g2 *= v.gd2; dens = (v.g1 - v.g2) * v.gNorm; if (dens < 0.03 && v.g2 < v.g1 * 0.5) { dens = 0; v.g1 = 0; } }
            else
            {
                v.nenv += (v.nTarget - v.nenv) * (v.nTarget > v.nenv ? v.nAtk : v.nRel);
                const double pr2 = v.phc * v.rc - v.phs * v.rs; v.phs = v.phc * v.rs + v.phs * v.rc; v.phc = pr2;
                const double lr = v.lfc * v.lc - v.lfs * v.ls; v.lfs = v.lfc * v.ls + v.lfs * v.lc; v.lfc = lr;
                if (v.pMode == 2) { const double h = 0.5 - 0.5 * v.phc; dens = v.nenv * h * h; }
                else dens = v.nenv * (1 - v.flutter * (0.5 + 0.25 * v.phs + 0.25 * v.lfs));
            }
            if (dens > 0.002 || v.pFirst)
            {
                r32 = rngStep (r32);
                if (r32 / 4294967296.0 < v.pRate * dens || v.pFirst)
                {
                    v.pFirst = false;
                    r32 = rngStep (r32); const double u = r32 / 4294967296.0; r32 = rngStep (r32); const double u2 = r32 / 4294967296.0;
                    const double A = v.pAmp * (0.25 + 0.75 * u * u);
                    if (v.pAll) gimp[(size_t) std::min (G - 1, (int) std::floor (u2 * G))] += A;
                    else { gimp[(size_t) (1 + std::min (G - 2, (int) std::floor (u2 * (G - 1))))] += A; gimp[0] += A * v.pBody; }
                }
                v.hlp1 += (nz - v.hlp1) * v.hA1; const double hp = nz - v.hlp1; v.hlp2 += (hp - v.hlp2) * v.hA2;
                hiss = v.hiss * dens * v.hlp2;
                busy = true;
            }
        }
        for (int g = 0; g < G; ++g) { glp[g] += (gimp[g] - glp[g]) * ga[g]; gimp[g] = 0; gx[g] = glp[g]; }
        double l = 0, r = 0;
        for (int k = 0; k < N; ++k)
        {
            const double x = gi[k] * (pulse + gx[(size_t) grp[k]]) + gn[k] * exN + gb[k] * bl;
            const double a = re[k], b = im[k];
            re[k] = c[k] * a - s[k] * b + x; const double y = s[k] * a + c[k] * b; im[k] = y;
            l += y * pl[k]; r += y * pr[k];
        }
        if (v.slap > 1e-6) { v.slp += (nz - v.slp) * v.slapA; const double sl = v.slap * (nz - v.slp); l += sl; r += sl; v.slap *= v.slapDec; }
        l += air + hiss; r += air + hiss * 0.8;
        if (v.fade > 0) { v.gainNow -= v.gainNow * v.fade; l *= v.gainNow; r *= v.gainNow; }
        L[off + i] = (float) ((double) L[off + i] + l * 0.25); R[off + i] = (float) ((double) R[off + i] + r * 0.25);
    }
    v.vrng = r32;
    for (int k = 0; k < N; ++k) energy += (re[k] < 0 ? -re[k] : re[k]) + (im[k] < 0 ? -im[k] : im[k]);
    for (int g = 0; g < G; ++g) energy += glp[g] < 0 ? -glp[g] : glp[g];
    const bool exciting = v.pulseI < v.pulseN || v.held || v.nenv > 1e-4 || (v.bAmp > 0 && v.b1 > 1e-4) || (v.part && v.pMode == 0 && v.g1 > 1e-4) || busy;
    if ((! exciting && energy < 3e-5) || (v.fade > 0 && v.gainNow < 1e-3)) { v.active = false; v.fade = 0; }
}
} // namespace mosaic::elements
