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
inline double orOne (double v) { return has (v) && v != 0 ? v : 1.0; }   // x || 1
inline double soft (double x) { const double a = x < 0 ? -x : x; if (a <= 0.7) return x; const double u = (a - 0.7) / 0.3, y = 0.7 + 0.3 * u / (1 + u); return x < 0 ? -y : y; }
// mallets: contact time x, contact noise +, hardness +   (index: 1 felt .. 5 finger)
constexpr double MALLETS[6][3] = { { 0, 0, 0 }, { 1.7, 0.02, -0.25 }, { 1.15, 0.03, -0.08 }, { 0.45, 0.14, 0.3 }, { 1.35, 0.18, -0.12 }, { 0.75, 0.08, 0.05 } };
}

int holdAuto (int inst)
{
    const auto& id = instruments()[(size_t) inst].id;
    if (id == "bowl" || id == "oceandrum" || id == "rainstick" || id == "chimes") return Rub;
    if (id == "gong" || id == "framedrum" || id == "handpan") return Roll;
    return -1;
}
constexpr double HOLD_T = 0.5, REPEAT_T = 0.2;

void Core::choke() { for (auto& v : voices) if (v.active) { v.fade = 1 - std::exp (-1 / (0.04 * sr)); v.held = false; v.holdLeft = 0; } }
void Core::setPressure (double pr) { press = clampd (pr, 0, 1); pm = 1 + 1.5 * press * P.pressDepth; }
void Core::setBend (double bend) { const double b = clampd (bend, -1, 1); if (b != bendPos) { bendPos = b; ++ver; } }

int instrumentIndex (const std::string& id)
{
    const auto& t = instruments();
    for (size_t i = 0; i < t.size(); ++i) if (t[i].id == id) return (int) i;
    return -1;
}

Core::Core (double sampleRate, uint32_t seed) : sr (sampleRate), rng (seed ? seed : 1)
{
    mInc = 120.0 / 60 / sr;
    w1c = std::cos (TAU * 0.7 * 32 / sr); w1s = std::sin (TAU * 0.7 * 32 / sr);
    w2c = std::cos (TAU * 1.9 * 32 / sr); w2s = std::sin (TAU * 1.9 * 32 / sr);
    const size_t len = (size_t) std::ceil (sr / 12) + 8;   // BREATH & AIR: the longest bore (12 Hz), made once
    for (auto& v : voices) { v.bb.assign (len, 0.0); v.jb.assign (len, 0.0); }
    dronePipe (0, 0); memW (0, 0.5); wKey = -1;   // trial 61: made here, not while playing
}

void Core::setParams (const Params& p)
{
    const double call0 = P.rCall;   // trial 63: the CALLBACK counter before
    const bool cond61 = p.heat != P.heat || p.wet != P.wet || p.hide != P.hide || p.fur != P.fur || p.tail != P.tail;
    const bool live = p.force != P.force || p.rate != P.rate || p.octave != P.octave || p.size != P.size || p.material != P.material
        || p.decay != P.decay || p.position != P.position || p.damp != P.damp || p.beat != P.beat || p.bendDepth != P.bendDepth;
    P = p; if (live) ++ver;
    P.heat = clampd (P.heat, 0, 1); P.wet = clampd (P.wet, 0, 1); P.hide = clampd (P.hide, 0, 1); P.lowAmt = clampd (P.lowAmt, 0, 1); P.skin = clampd (P.skin, 0, 1);
    P.presence = clampd (P.presence, 0, 1); P.warmth = clampd (P.warmth, 0, 1); P.tail = clampd (P.tail, 0, 1); P.droneLvl = clampd (P.droneLvl, 0, 1.5);
    if (cond61) ++ver;
    pm = 1 + 1.5 * press * P.pressDepth;
    // a breath gesture on a struck instrument plays its nearest struck gesture
    // the phrase: clamped as the page's setParams does; the SEQ's tempo as beats per sample
    P.human = clampd (P.human, 0, 1); P.bpm = clampd (P.bpm, 20, 400); mInc = P.bpm / 60 / sr;
    P.mN = P.mN < 0 ? 0 : P.mN > 32 ? 32 : P.mN; P.mCycle = clampd (P.mCycle, 0.25, 64);
    for (int i = 0; i < P.mN; ++i) { const size_t k = (size_t) i; P.mPos[k] = clampd (P.mPos[k], 0, 64); P.mDur[k] = clampd (P.mDur[k], 0.01, 64); if (P.mCode[k] < 0 || P.mCode[k] >= 11520) P.mCode[k] = 0;
        P.mVel[k] = clampd (P.mVel[k], 0, 1.5); P.mGl[k] = clampd (P.mGl[k], 0.001, 2); P.mVox[k] = clampd (P.mVox[k], -99, 24); P.mBend[k] = clampd (P.mBend[k], -12, 12); }
    if (! instruments()[(size_t) P.inst].hasBreath && P.excite >= Blow) P.excite = P.excite == Swell ? Rub : P.excite == Sigh ? Breathe : P.excite == Pulse || P.excite == Cascade ? Roll : Strike;
    setParamsRy (p, call0);   // trials 63, 64, 69 (ElementsRhythm.cpp)
}

int Core::activeB() const { int n = 0; for (const auto& v : voices) if (v.active) ++n; return n; }

Core::Voice* Core::alloc()
{
    int count = 0; Voice* oldest = nullptr;
    for (auto& v : voices) if (v.active && ! (v.fade > 0)) { ++count; if (! oldest || v.age < oldest->age) oldest = &v; }
    if (count >= P.voices && oldest) oldest->fade = 1 - std::exp (-1 / (0.005 * sr));
    for (auto& v : voices) if (! v.active) { v.ba = false; return &v; }
    Voice* any = nullptr; for (auto& v : voices) if (v.fade > 0 && (! any || v.age < any->age)) any = &v;
    Voice* r = any ? any : oldest; r->ba = false; return r;
}

double Core::noteHz (const Instrument& I, int note) const
{
    const double sizeOct = (0.5 - P.size) * 2 * I.sizeSemis / 12;
    return 440 * std::pow (2.0, (note + I.transpose + 12 * P.octave - 69) / 12 + sizeOct);
}

void Core::tune (Voice& v)
{
    if (v.ba) return;
    const auto& I = instruments()[(size_t) v.inst];
    const double fNote = noteHz (I, v.note), tuneR = fNote / (440 * std::pow (2.0, (60.0 - 69) / 12));
    const double tMul = std::pow (2.0, (P.decay - 0.5) * 4) * std::pow (2.0, (P.size - 0.5) * 2 * I.sizeDecay);
    const double slope = I.slope0 + (I.slope1 - I.slope0) * P.material;
    const double stretch = 1 + I.stretch * (P.material - 0.5) * 2;
    const double split = P.beat <= 0.5 ? P.beat * 2 : 1 + (P.beat - 0.5) * 6;
    const double damp = v.held || v.sustained ? 1.0 : 1 - 0.97 * P.damp;
    const int ex = v.excite; const Excite* X = ex == Rub || ex == Scrape ? &I.rub : ex == Breathe ? &I.breathe : nullptr;
    const double pos = clampd (P.position + v.vpo + 0.5 * P.bendDepth * bendPos, 0, 1); const bool membrane = I.core == 1;
    const Cond* CN = membrane ? &cond() : nullptr; const bool RV = membrane && ! P.bright;   // trial 61
    for (int n = 0; n < v.n; ++n)
    {
        const auto& g = I.groups[(size_t) v.grp[n]]; const int k = v.mk[n]; const auto& m = g.modes[(size_t) k]; const int d = v.md[n];
        const double f0 = g.noteBase ? fNote * g.mul : g.baseHz * std::pow (tuneR, g.follow);
        const double ratio = m.ratio > 1 ? std::pow (m.ratio, stretch) : m.ratio;
        const bool nb = g.noteBase;
        const double f = f0 * (CN && nb ? CN->pit * (RV ? 1 + 0.06 * press * P.pressDepth : 1.0) : 1.0) * ratio + (d ? m.split * split * (0.5 + 0.5 * P.material) : 0.0)
            + (d && CN && CN->un != 0 && ! (m.split > 0) ? f0 * CN->pit * ratio * CN->un * split : 0.0);
        const double T = clampd ((has (g.t1) && g.t1 != 0 ? g.t1 : I.t1) * tMul * (CN && nb ? CN->ring : 1.0) * (RV && nb ? memT (k, pos) / (1 + 1.5 * press * P.pressDepth) : 1.0)
            * (nb && k < 2 && P.tail != 0.5 ? std::pow (2.0, (P.tail - 0.5) * 3) : 1.0) * m.tscale * std::pow (ratio, -slope - (CN && nb ? CN->slope : 0.0)) * (d ? 0.9 : 1.0) * damp, 0.004, 120);
        const double R = f >= 0.45 * sr || f <= 10 ? 0.0 : std::exp (-6.907755278982137 / (T * sr)), w = TAU * f / sr;
        v.R[n] = R; v.w[n] = w; v.c[n] = R * std::cos (w); v.s[n] = R * std::sin (w);
        const double posW = RV && nb ? memW (k, pos) : (membrane ? (m.axi != 0 ? 1 + (0.5 - pos) * 1.4 : 1 + (pos - 0.5) * 1.2) : 1.0) * std::pow ((double) (k + 1), (pos - 0.5) * 1.2);
        const double a = R == 0 ? 0.0 : m.amp * (m.split > 0 ? (d ? 0.45 : 0.55) : 1.0) * (has (g.exc) ? g.exc : 1.0) * posW
            * (CN && nb ? (k == 0 ? CN->low : 1 + CN->hi * k / 7) : 1.0) * (v.dp[(size_t) n] && ! (m.split > 0) ? (d ? 0.45 : 0.55) : 1.0);
        v.gi[n] = a;
        const double tilt = X && has (X->tilt) && X->tilt != 0 ? std::pow (1.0 / (double) (k + 1), X->tilt) : 1.0;
        v.gn[n] = a * std::sqrt (1 - R * R) * tilt * 40 * (has (g.noise) ? g.noise : 1.0);
        v.gb[n] = I.hasBloom && k >= I.bloomFrom ? a * std::sqrt (1 - R * R) * 40 : 0;
    }
    v.ver = ver;
    v.liveF = (0.15 + 0.85 * P.force) / (0.15 + 0.85 * v.force0);
    v.rollIv = (int) jsRound (sr / (3 * std::pow (2.0, P.rate * 3)));
    v.scrRate = (200 + 1800 * P.rate) * (0.3 + 0.7 * P.force) / sr;
    v.ssc = std::cos (TAU * (0.5 + 2.5 * P.rate) / sr); v.sss = std::sin (TAU * (0.5 + 2.5 * P.rate) / sr);
    v.wMoved = true;
}

void Core::noteOnB (uint64_t id, int note, double vel)
{
    if (instruments()[(size_t) P.inst].drones > 0) droneOn (id, note, vel); else noteOn0 (id, note, vel);
}
void Core::noteOn0 (uint64_t id, int note, double vel)
{
    if (instruments()[(size_t) P.inst].hasBreath) { baOn (id, note, vel); return; }
    const auto& I = instruments()[(size_t) P.inst];
    const double v01 = clampd (vel / 127, 0, 1);
    Voice* vp = nullptr;
    for (auto& x : voices) if (x.active && ! (x.fade > 0) && x.note == note && x.inst == P.inst && x.excite == P.excite) { vp = &x; break; }
    const bool fresh = ! vp;
    if (fresh) vp = alloc();
    Voice& v = *vp;
    const double since = fresh ? 1e12 : (double) (t - v.onT); v.onT = t;
    v.id = id; v.note = note; v.age = ++ageCount; v.held = true; v.sustained = false; v.inst = P.inst; v.excite = P.excite;
    v.vrng = rngStep (rng ^ (uint32_t) ((uint32_t) (note + 1) * 0x9e3779b1u)); rng = rngStep (rng);
    const double force = P.force; const double* mal = MALLETS[P.mallet == 0 ? I.mallet : P.mallet];
    const double hard = clampd (force * (0.55 + 0.45 * v01) + (P.material - 0.5) * 0.3 + mal[2], 0, 1);
    const double amp = I.gain * (0.15 + 0.85 * force) * std::pow (0.2 + 0.8 * v01, 1.3);
    v.force0 = force;
    v.vpo = I.core == 1 && ! P.bright ? (v01 - 0.65) * 0.6 + ((double) (v.vrng >> 8) / 16777216 - 0.5) * 0.08 : 0.0;   // trial 61: the stroke
    const int ex = P.excite; const Excite* X = ex == Rub || ex == Scrape ? &I.rub : ex == Breathe ? &I.breathe : nullptr;
    const bool struck = ex == Strike || ex == Flam || ex == Roll;
    const bool isPart = I.core == 2;
    if (fresh)
    {
        int n = 0;
        for (size_t gi = 0; gi < I.groups.size(); ++gi)
        {
            if ((int) gi >= MAXG) break;
            const auto& g = I.groups[gi];
            for (size_t k = 0; k < g.modes.size(); ++k)
            {
                const int pairs = g.modes[k].split > 0 || (I.core == 1 && ! P.bright && g.noteBase && g.modes[k].axi == 0) ? 2 : 1;
                for (int d = 0; d < pairs; ++d)
                {
                    if (n >= MAXM) break;
                    v.grp[n] = (int) gi; v.mk[n] = (int) k; v.md[n] = d; v.re[n] = 0; v.im[n] = 0; v.dp[(size_t) n] = (unsigned char) (pairs - 1);
                    const double pp = clampd (g.pan + I.width * (std::fmod (n * 0.6180339887498949, 1.0) * 2 - 1) * (g.pan != 0 ? 0.3 : 1.0), -1, 1);
                    v.pl[n] = std::sqrt (0.5 * (1 - pp)); v.pr[n] = std::sqrt (0.5 * (1 + pp));
                    ++n;
                }
            }
            v.gimp[gi] = 0; v.glp[gi] = 0;
        }
        v.n = n; v.ng = std::min ((int) I.groups.size(), MAXG);
        v.np2 = 0; for (int j = 0; j < n; ++j) if (v.grp[(size_t) j] == 0 && v.md[(size_t) j] == 1) ++v.np2;
        v.nlp = 0; v.nenv = 0; v.phc = 1; v.phs = 0; v.lfc = 1; v.lfs = 0; v.hlp1 = 0; v.hlp2 = 0; v.slp = 0;
        v.wc1 = 1; v.ws1 = 0; v.wc2 = 1; v.ws2 = 0; v.slosh = 0; v.wCount = 0; v.scc = 1; v.scs = 0; v.gl = 0; v.glN = 0;
    }
    for (int gi = 0; gi < v.ng; ++gi) v.ga[(size_t) gi] = 1 - std::exp (-TAU * (2000 + 12000 * hard) / sr);
    tune (v);
    v.amp = amp; v.active = true; v.fade = 0; v.gainNow = 1;
    const auto& g0 = I.groups[0];
    const double f1 = g0.noteBase ? noteHz (I, note) * g0.mul : g0.baseHz;
    const double contact = std::min ((I.contact0 + (I.contact1 - I.contact0) * hard) * mal[0] * (I.core == 1 ? cond().atk : 1.0), (0.33 / f1 / (I.core == 1 ? cond().pit : 1.0)) * (1 - 0.85 * hard));
    v.pulseN = (int) std::max (2.0, jsRound (contact * sr)); v.pulseI = 0; v.pulseAmp = amp * (struck && ! isPart ? 1.0 : 0.0);
    v.pc = std::cos (TAU / v.pulseN); v.ps = std::sin (TAU / v.pulseN); v.pxr = 1; v.pxi = 0;
    v.strikeNoise = I.strikeNoise + mal[1];
    if (ex == Flam) { v.pulseAmp *= 0.45; v.pulse2 = (int) jsRound ((0.018 + 0.03 * (1 - P.rate)) * sr); v.pulse2Amp = 1 / 0.45; }
    else { v.pulse2 = I.hasDouble && struck ? (int) jsRound (I.double0 * sr) : -1; v.pulse2Amp = I.hasDouble ? I.double1 : 0; }
    v.roll = ex == Roll; v.rollT = v.rollIv; v.rollAlt = 0; v.rollEnv = 1;
    v.noiseOn = X && ! isPart; v.nTarget = v.noiseOn ? 1 : 0;
    if (X && ! isPart) excNoise (v, ex);
    else { v.nGain = 0; v.rotDepth = 0; v.rc = 1; v.rs = 0; v.air = 0; v.scrAmp = 0; }
    if (I.hasBloom && struck)
    {
        const double ta = I.bloomTa, td = I.bloomTd * std::pow (2.0, (P.size - 0.5)), tp = std::log (td / ta) * ta * td / (td - ta);
        v.b1 = 1; v.b2 = 1; v.bd1 = std::exp (-1 / (td * sr)); v.bd2 = std::exp (-1 / (ta * sr));
        v.bAmp = amp * I.bloomAmt * force * force / (std::exp (-tp / td) - std::exp (-tp / ta));
    }
    else { v.b1 = 0; v.b2 = 0; v.bd1 = 0; v.bd2 = 0; v.bAmp = 0; }
    v.glAmt = I.hasGlide && struck ? I.glideAmt * force * (0.4 + 0.6 * v01) * (I.core == 1 ? cond().glide * (1 + 1.5 * v.vpo) : 1.0) : 0;
    if (v.glAmt > 0) { v.gl = v.glAmt; v.glN = std::min (I.glideModes + (I.core == 1 && ! P.bright ? v.np2 : 0), v.n); }
    v.glDec = I.hasGlide ? std::exp (-32 / (I.glideTau * sr)) : 0;
    v.slap0 = I.hasSlap && struck ? I.slapLevel * amp * (0.3 + 0.7 * hard) * 4 * (1 + mal[1] * 3) * (I.core == 1 && P.fur ? 0.4 : 1.0) : 0;
    v.slap = v.slap0; v.slapDec = I.hasSlap ? std::exp (-1 / (I.slapDecay * sr)) : 0; v.slapA = I.hasSlap ? 1 - std::exp (-TAU * I.slapHp / sr) : 0;
    v.slapB = I.hasSlap && I.slapLp > 0 ? 1 - std::exp (-TAU * I.slapLp / sr) : 0; if (fresh) v.slq = 0;
    v.bright = P.bright; if (fresh) { v.slp2 = 0; v.slq2 = 0; v.slq3 = 0; }   // trial 61
    if (I.core == 1 && ! P.bright) memOn (v, I, note, v01, fresh, struck); else v.mb = false;
    lowOn (v, I, note, v01, struck);
    if (struck) v.slosh = 1;
    v.sloshDec = std::exp (-32 / (0.5 * sr));
    if (isPart)
    {
        const double sz = std::pow (2.0, (P.size - 0.5) * 1.2);
        v.part = true; v.pRate = I.pRate * (0.2 + 0.8 * force) / sr; v.pBody = I.pBody; v.pAll = I.pAll;
        v.pAmp = amp * I.pGrain; v.hiss = I.pHiss * amp; v.hA1 = 1 - std::exp (-TAU * I.pHissHp / sr); v.hA2 = 1 - std::exp (-TAU * I.pHissLp / sr);
        v.hOpen = I.pHissOpen; v.cluster = I.pCluster; v.clN = 0; v.clT = 0;
        v.rumble = I.pRumble * amp; v.nlpA = 1 - std::exp (-TAU * 300 / sr);
        v.flutter = ex == Scrape ? 0.9 : I.pFlutter; v.pFirst = struck && ex != Roll && I.pAll;
        v.pMode = ex == Roll ? 3 : struck ? 0 : ex == Breathe ? 2 : 1;
        if (v.pMode == 0)
        {
            const double ta = I.pStrikeTa * sz, td = I.pStrikeTd * sz, tp = std::log (td / ta) * ta * td / (td - ta);
            v.g1 = 1; v.g2 = 1; v.gd1 = std::exp (-1 / (td * sr)); v.gd2 = std::exp (-1 / (ta * sr)); v.gNorm = 1 / (std::exp (-tp / td) - std::exp (-tp / ta));
        }
        else
        {
            const Excite& X2 = ex == Breathe ? I.breathe : I.rub;
            const double xg = orOne (X2.gain) * (ex == Scrape ? I.scrapeGain : 1.0);
            v.pAmp *= xg; v.hiss *= xg; v.rumble *= xg;
            v.g1 = 0; v.g2 = 0; v.nTarget = 1; v.nAtk = 1 - std::exp (-1 / (X2.attack * sr)); v.nRel = 1 - std::exp (-1 / (X2.release * sr));
            const double per = ex == Breathe ? I.breathe.period * sz : 1 / 0.9;
            v.rc = std::cos (TAU / (per * sr)); v.rs = std::sin (TAU / (per * sr));
        }
        v.lc = std::cos (TAU * 0.37 / sr); v.ls = std::sin (TAU * 0.37 / sr);
    }
    else v.part = false;
    v.holdLeft = 0; v.holdG = P.hold == -2 ? holdAuto (P.inst) : P.hold;
    if (struck && ex != Roll)
    {
        if (P.repeat && since < P.repeatT * sr) beginGesture (v, Roll);
        else if (v.holdG != -1) v.holdLeft = (int) jsRound (P.holdT * sr);
    }
}

void Core::excNoise (Voice& v, int ex)
{
    const auto& I = instruments()[(size_t) v.inst]; const double amp = v.amp, force = v.force0;
    const Excite* X = ex == Breathe ? &I.breathe : &I.rub;
    v.nAtk = 1 - std::exp (-1 / ((ex == Scrape ? 0.12 : X->attack) * sr)); v.nRel = 1 - std::exp (-1 / (X->release * sr));
    v.nlpA = 1 - std::exp (-TAU * (ex == Scrape ? 6000 : X->lp) * (0.6 + 0.8 * P.material) / sr);
    v.nGain = amp * X->gain * (0.4 + 0.6 * force) * (ex == Scrape ? 0.35 * I.scrapeGain : 1.0);
    const double rot = ex == Rub ? X->rot : ex == Scrape ? 0.0 : 1 / X->period;
    v.rotDepth = ex == Rub ? X->rotDepth : ex == Scrape ? 0.0 : X->depth; v.rc = std::cos (TAU * rot / sr); v.rs = std::sin (TAU * rot / sr);
    v.air = ex == Breathe ? (has (X->air) ? X->air : 0) * amp : 0;
    v.scrAmp = ex == Scrape ? amp * 0.06 * I.scrapeGain : 0;
}

void Core::beginGesture (Voice& v, int g)
{
    const auto& I = instruments()[(size_t) v.inst];
    if (v.part)
    {
        const Excite& X2 = g == Breathe ? I.breathe : I.rub; const double sz = std::pow (2.0, (P.size - 0.5) * 1.2);
        const double xg = orOne (X2.gain) * (g == Scrape ? I.scrapeGain : 1.0);
        v.pAmp *= xg; v.hiss *= xg; v.rumble *= xg;
        v.g1 = 0; v.g2 = 0; v.nTarget = 1; v.nAtk = 1 - std::exp (-1 / (X2.attack * sr)); v.nRel = 1 - std::exp (-1 / (X2.release * sr));
        const double per = g == Breathe ? I.breathe.period * sz : 1 / 0.9;
        v.rc = std::cos (TAU / (per * sr)); v.rs = std::sin (TAU / (per * sr));
        v.pMode = g == Roll ? 3 : g == Breathe ? 2 : 1; v.rollEnv = 1;
        v.flutter = g == Scrape ? 0.9 : I.pFlutter; v.pFirst = false;
        if (g != Roll) v.excite = g;
    }
    else if (g == Roll) { v.roll = true; v.rollT = v.rollIv; v.rollEnv = 1; }
    else { v.excite = g; tune (v); excNoise (v, g); v.noiseOn = true; v.nTarget = 1; }
}

void Core::release (Voice& v) { v.held = false; v.sustained = false; v.nTarget = 0; v.roll = false; v.holdLeft = 0; if (P.damp > 0) tune (v); }
void Core::noteOffB (uint64_t id) { droneOff (id); }
void Core::noteOff0 (uint64_t id)
{
    if (baOff (id)) return;
    for (auto& v : voices) if (v.active && v.id == id && v.held) { if (sustainOn) v.sustained = true; else release (v); }
}
void Core::sustain (bool on)
{
    sustainOn = on;
    if (! on) for (auto& v : voices) if (v.active && v.sustained) release (v);
}
void Core::panicB() { dN = 0; baN = 0; for (auto& v : voices) v.active = false; }

void Core::renderB (float* L, float* R, int off, int n)
{
    for (int i = 0; i < n; ++i) { L[off + i] = 0; R[off + i] = 0; }
    for (auto& v : voices) if (v.active) { if (v.ver != ver) tune (v); renderVoice (v, L, R, off, n); }
    if (bodyOn || bodyActive()) bodyFx (L, R, off, n);   // trial 61: ENHANCE (BASS, SKIN, PRESENCE, WARMTH)
    // TONE: CUTOFF and RESO (a TPT state-variable low-pass, glided over ~10 ms); wide open with no resonance it is skipped
    const double tgt = P.cutoff;
    if (tgt < 0.999 || P.reso > 0 || fOn)
    {
        fOn = true; const double gl = 1 - std::exp (-1 / (0.01 * sr)), k = 0.06 + 1.94 * std::pow (1 - P.reso, 1.6), comp = 1 / (1 + 0.6 * P.reso);
        double f = fc, a1 = 0, a2 = 0, a3 = 0, last = -1, l1 = f1L, l2 = f2L, r1 = f1R, r2 = f2R;
        for (int i = off; i < off + n; ++i)
        {
            f += (tgt - f) * gl;
            if (f != last) { last = f; const double g2 = std::tan (TAU * 0.5 * std::min (60 * std::pow (200.0, f), 0.45 * sr) / sr); a1 = 1 / (1 + g2 * (g2 + k)); a2 = g2 * a1; a3 = g2 * a2; }
            double v3 = (double) L[i] - l2, v1 = a1 * l1 + a2 * v3, v2 = l2 + a2 * l1 + a3 * v3; l1 = 2 * v1 - l1; l2 = 2 * v2 - l2; L[i] = (float) (v2 * comp);
            v3 = (double) R[i] - r2; v1 = a1 * r1 + a2 * v3; v2 = r2 + a2 * r1 + a3 * v3; r1 = 2 * v1 - r1; r2 = 2 * v2 - r2; R[i] = (float) (v2 * comp);
        }
        fc = f; f1L = l1; f2L = l2; f1R = r1; f2R = r2;
        if (tgt >= 0.999 && P.reso <= 0 && f > 0.9989 && std::abs (l1) + std::abs (r1) < 1e-9) { fOn = false; fc = 1; f1L = f2L = f1R = f2R = 0; }
    }
    const double g = P.level;
    for (int i = off; i < off + n; ++i) { L[i] = (float) soft ((double) L[i] * g); R[i] = (float) soft ((double) R[i] * g); }
    t += n;
    mBeat += n * mInc;
}
void Core::idle (int n) { t += n; mBeat += n * mInc; }
void Core::mouthSync (double beat) { mBeat = beat; mSyncT = (double) t; }

void Core::renderVoice (Voice& v, float* L, float* R, int off, int n)
{
    if (v.ba) { baRender (v, L, R, off, n); return; }
    const int N = v.n, G = v.ng;
    auto &re = v.re, &im = v.im, &c = v.c, &s = v.s, &gi = v.gi, &gn = v.gn, &gb = v.gb, &pl = v.pl, &pr = v.pr;
    auto& grp = v.grp; auto &gimp = v.gimp, &glp = v.glp, &ga = v.ga, &gx = v.gx;
    const double water = P.water, fl = v.liveF * pm;
    uint32_t r32 = v.vrng; double energy = 0; bool busy = false;
    for (int i = 0; i < n; ++i)
    {
        if (v.holdLeft > 0 && --v.holdLeft == 0 && v.held) beginGesture (v, v.holdG);
        if (v.glN > 0 || water > 0 || v.wMoved)
        {
            if (v.wCount == 0)
            {
                double a = v.wc1 * w1c - v.ws1 * w1s; v.ws1 = v.wc1 * w1s + v.ws1 * w1c; v.wc1 = a;
                a = v.wc2 * w2c - v.ws2 * w2s; v.ws2 = v.wc2 * w2s + v.ws2 * w2c; v.wc2 = a;
                const double mw = 1 + water * (0.018 * v.ws1 + 0.01 * v.ws2 - 0.025 * v.slosh);
                v.slosh *= v.sloshDec;
                const double m = 1 + v.gl;
                for (int k = 0; k < N; ++k) { const double w = v.w[(size_t) k] * (k < v.glN ? m : 1.0) * mw; c[(size_t) k] = v.R[(size_t) k] * std::cos (w); s[(size_t) k] = v.R[(size_t) k] * std::sin (w); }
                v.gl *= v.glDec;
                if (v.gl < 1e-5) { v.gl = 0; v.glN = 0; }
                v.wMoved = water > 0 || v.glN > 0;
            }
            v.wCount = (v.wCount + 1) & 31;
        }
        r32 = rngStep (r32); const double nz = r32 / 2147483648.0 - 1;
        if (v.roll)
        {
            if (--v.rollT <= 0)
            {
                r32 = rngStep (r32); const double u = r32 / 4294967296.0;
                v.rollT = (int) std::max (16.0, jsRound (v.rollIv * (0.88 + 0.24 * u))); v.rollAlt ^= 1;
                v.pulseI = 0; v.pxr = 1; v.pxi = 0; v.pulseAmp = v.part ? 0.0 : v.amp * fl * (0.65 + 0.35 * u) * (v.rollAlt ? 0.85 : 1.0);
                if (v.glAmt > 0) { v.gl = v.glAmt * 0.6; v.glN = std::min (4, N); }
                v.slap = v.slap0 * 0.7; v.slosh = 1; v.rollEnv = 1;
            }
        }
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
        double exN = 0, air = 0, grain = 0;
        if (v.nGain > 0)
        {
            v.nenv += (v.nTarget - v.nenv) * (v.nTarget > v.nenv ? v.nAtk : v.nRel);
            v.nlp += (nz - v.nlp) * v.nlpA;
            const double pr2 = v.phc * v.rc - v.phs * v.rs; v.phs = v.phc * v.rs + v.phs * v.rc; v.phc = pr2;
            const double mod = v.excite == Rub ? 1 + v.rotDepth * v.phs : 1 - v.rotDepth * (0.5 + 0.5 * v.phc);
            exN = v.nGain * fl * v.nenv * v.nlp * mod;
            air = v.air * v.nenv * mod * (nz - v.nlp);
            if (v.scrAmp > 0)
            {
                const double sr2 = v.scc * v.ssc - v.scs * v.sss; v.scs = v.scc * v.sss + v.scs * v.ssc; v.scc = sr2;
                const double stroke = v.scs < 0 ? -v.scs : v.scs;
                r32 = rngStep (r32);
                if (r32 / 4294967296.0 < v.scrRate * v.nenv * (0.2 + 0.8 * stroke)) { r32 = rngStep (r32); grain = v.scrAmp * fl * (0.3 + 0.7 * (r32 / 4294967296.0)) * ((r32 & 1u) ? 1.0 : -1.0); }
                exN *= 0.5 + 0.5 * stroke;
            }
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
                else if (v.pMode == 3) { v.rollEnv *= 0.9995; dens = v.nenv * v.rollEnv; }
                else dens = v.nenv * (1 - v.flutter * (0.5 + 0.25 * v.phs + 0.25 * v.lfs));
                dens *= fl;
            }
            if (dens > 0.002 || v.pFirst || v.clN > 0)
            {
                r32 = rngStep (r32);
                bool hit = r32 / 4294967296.0 < v.pRate * dens || v.pFirst; double scale = 1;
                if (! hit && v.clN > 0 && --v.clT <= 0) { hit = true; scale = 0.6; v.clN--; }
                if (hit)
                {
                    v.pFirst = false;
                    r32 = rngStep (r32); const double u = r32 / 4294967296.0; r32 = rngStep (r32); const double u2 = r32 / 4294967296.0;
                    const double A = v.pAmp * scale * (0.25 + 0.75 * u * u);
                    if (v.pAll) gimp[(size_t) std::min (G - 1, (int) std::floor (u2 * G))] += A;
                    else { gimp[(size_t) (1 + std::min (G - 2, (int) std::floor (u2 * (G - 1))))] += A; gimp[0] += A * v.pBody; }
                    if (scale == 1 && v.cluster > 0 && u < v.cluster) { v.clN = 1 + (int) std::floor (u2 * 3); v.clT = 40 + (int) std::floor (u * 360); }
                }
                v.hlp1 += (nz - v.hlp1) * v.hA1; const double hp = nz - v.hlp1;
                v.hlp2 += (hp - v.hlp2) * v.hA2 * (1 - v.hOpen + v.hOpen * (dens < 1 ? 0.35 + 0.65 * dens : 1.0));
                hiss = v.hiss * dens * v.hlp2;
                if (v.rumble > 0) { v.nlp += (nz - v.nlp) * v.nlpA; exN = v.rumble * dens * v.nlp; }
                busy = true;
            }
        }
        for (int g = 0; g < G; ++g) { glp[(size_t) g] += (gimp[(size_t) g] - glp[(size_t) g]) * ga[(size_t) g]; gimp[(size_t) g] = 0; gx[(size_t) g] = glp[(size_t) g] + grain; }
        if (v.chk > 0) { v.chk--; const double q = v.chkG; for (int k = 0; k < N; ++k) { re[(size_t) k] *= q; im[(size_t) k] *= q; } }   // trial 61
        double l = 0, r = 0;
        for (int k = 0; k < N; ++k)
        {
            const double x = gi[(size_t) k] * (pulse + gx[(size_t) grp[(size_t) k]]) + gn[(size_t) k] * exN + gb[(size_t) k] * bl;
            const double a = re[(size_t) k], b = im[(size_t) k];
            re[(size_t) k] = c[(size_t) k] * a - s[(size_t) k] * b + x; const double y = s[(size_t) k] * a + c[(size_t) k] * b; im[(size_t) k] = y;
            l += y * pl[(size_t) k]; r += y * pr[(size_t) k];
        }
        if (v.slap > 1e-6 && v.bright) { v.slp += (nz - v.slp) * v.slapA; double sl = v.slap * (nz - v.slp); if (v.slapB > 0) { v.slq += (sl - v.slq) * v.slapB; sl = v.slq; } l += sl; r += sl; v.slap *= v.slapDec; }
        else if (v.slap > 1e-6)   // trial 61: the slap re-voiced, two stages below its band and three above (no hi-hat fizz)
        { v.slp += (nz - v.slp) * v.slapA; v.slp2 += ((nz - v.slp) - v.slp2) * v.slapA; double sl = v.slap * ((nz - v.slp) - v.slp2);
          if (v.slapB > 0) { v.slq += (sl - v.slq) * v.slapB; v.slq2 += (v.slq - v.slq2) * v.slapB; v.slq3 += (v.slq2 - v.slq3) * v.slapB; sl = v.slq3 * 1.25; } l += sl; r += sl; v.slap *= v.slapDec; }
        if (v.mb) { r32 = rngStep (r32); memBack (v, l, r, r32 / 2147483648.0 - 1); l = v.ol; r = v.orr; }
        if (v.lowA > 1e-6) { const double y = lowTick (v); l += y; r += y; }
        l += air + hiss; r += air + hiss * 0.8;
        if (v.fade > 0) { v.gainNow -= v.gainNow * v.fade; l *= v.gainNow; r *= v.gainNow; }
        L[off + i] = (float) ((double) L[off + i] + l * 0.25); R[off + i] = (float) ((double) R[off + i] + r * 0.25);
    }
    v.vrng = r32;
    for (int k = 0; k < N; ++k) energy += (re[(size_t) k] < 0 ? -re[(size_t) k] : re[(size_t) k]) + (im[(size_t) k] < 0 ? -im[(size_t) k] : im[(size_t) k]);
    for (int g = 0; g < G; ++g) energy += glp[(size_t) g] < 0 ? -glp[(size_t) g] : glp[(size_t) g];
    const bool exciting = v.lowA > 1e-5 || v.pulseI < v.pulseN || v.held || v.nenv > 1e-4 || (v.bAmp > 0 && v.b1 > 1e-4) || (v.part && v.pMode == 0 && v.g1 > 1e-4) || busy;
    if ((! exciting && energy < 3e-5) || (v.fade > 0 && v.gainNow < 1e-3)) { v.active = false; v.fade = 0; }
}
} // namespace mosaic::elements
