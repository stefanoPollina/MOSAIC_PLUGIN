// RESONANT ELEMENTS, RHYTHMS (trials 63, 64, 69): elements-dsp.js's RY, GS, EQ and Q9 blocks, line for line, in the page's order.
// The page wraps RECore's methods one block after another; here each wrapper is its own method, called in the same chain:
//   noteOn:       Q9 (RUN WITH SEQ) -> EQ (the ENHANCE bus) -> RY (the rhythm) -> the instrument (noteOnB, with trial 61's drone flutes)
//   noteOff:      Q9 -> RY -> noteOffB          render: Q9 -> EQ -> RY -> renderB          activeVoices: Q9 -> EQ -> RY -> activeB
//   setParams:    base -> RY -> GS -> Q9        ryFill: GS -> RY                            ryStrike: Q9 -> GS -> RY (-> noteOnB / noteOffB)
// The page's own sine and exp (baSin, baExp) where it uses them; no allocation while playing (the queues are reserved here, the TAIL's
// combs are made the first time a breath instrument needs them, as the page does).
#include "ElementsCore.h"
#include <algorithm>
#include <cmath>

namespace mosaic::elements
{
namespace
{
constexpr double R_PI = 3.141592653589793, R_TAU = 6.283185307179586, R_HPI = 1.5707963267948966, R_LN2 = 0.6931471805599453;
inline double clampd (double v, double a, double b) { return v < a ? a : v > b ? b : v; }
inline double jsRound (double x) { return std::floor (x + 0.5); }
inline uint32_t rngStep (uint32_t s) { return s * 1664525u + 1013904223u; }
inline double baSin (double x)
{
    const double k = std::floor (x / R_TAU + 0.5); double r = x - k * R_TAU;
    if (r > R_HPI) r = R_PI - r; else if (r < -R_HPI) r = -R_PI - r;
    const double z = r * r;
    return r * (1 + z * (-1.0 / 6 + z * (1.0 / 120 + z * (-1.0 / 5040 + z * (1.0 / 362880 + z * (-1.0 / 39916800 + z * (1.0 / 6227020800 + z * (-1.0 / 1307674368000))))))));
}
inline double baExp (double x)
{
    if (x < -700) return 0; if (x > 700) x = 700;
    const double k = std::floor (x / R_LN2 + 0.5), r = x - k * R_LN2;
    double p = 1; for (int i = 14; i >= 1; --i) p = 1 + r * p / i;
    if (k > 0) for (int i = 0; i < (int) k; ++i) p *= 2; else for (int i = 0; i < (int) -k; ++i) p *= 0.5;
    return p;
}
inline double baExp2 (double y) { return baExp (y * R_LN2); }
inline int32_t toInt32 (double x) { return (int32_t) (uint32_t) (int64_t) x; }   // ToInt32 of an integral double
// the page's hash (Math.imul and >>> 0, two LCG steps)
inline double ryHash (int i, double c, uint32_t salt)
{
    uint32_t u = ((uint32_t) (i + 1) * 0x9e3779b1u) ^ ((uint32_t) toInt32 (c + 11) * 0x85ebca6bu) ^ salt;
    u = rngStep (rngStep (u)); return u / 4294967296.0;
}
// the tempo of the ACCEL wave at u (0..1): up to x2 over 60 %, held to 80 %, back down to x0.67
inline double accel (double u) { return u < 0.6 ? 0.67 * std::pow (2 / 0.67, u / 0.6) : u < 0.8 ? 2 : 2 * std::pow (0.67 / 2, (u - 0.8) / 0.2); }
// each bus instrument's peak at its defaults (EQ_PK)
double eqPeak (const std::string& id)
{
    static const std::pair<const char*, double> T[] = { { "oceandrum", 0.33 }, { "rainstick", 0.92 }, { "chimes", 0.17 }, { "naf", 0.39 }, { "fujara", 0.75 }, { "shakuhachi", 0.48 },
        { "didgeridoo", 0.93 }, { "conch", 0.37 }, { "droneflute", 0.66 }, { "tripleflute", 0.83 } };
    for (const auto& e : T) if (id == e.first) return e.second;
    return 0.5;
}
constexpr int TD[4] = { 1433, 1601, 1867, 2053 };
inline bool isBus (const Instrument& I) { return I.hasBreath || I.core == 2; }
inline int lowMode (const Params& P) { return P.lowAmt > 0 ? (P.low == 1 ? 1 : P.low == 2 ? 2 : P.low == 3 ? 3 : 0) : 0; }
inline double fabsf2 (float x) { const double d = x; return d < 0 ? -d : d; }
}

// ---------------- setParams: RY, then GS, then Q9 ----------------
void Core::setParamsRy (const Params& p, double call0)
{
    if (ryHeld.capacity() < 32) { ryHeld.reserve (32); ryQ.reserve (4096); }
    // RY
    P.rHuman = clampd (p.rHuman, 0, 1); P.rAccel = clampd (p.rAccel, 0, 60); P.rTimer = clampd (p.rTimer, 0, 120);
    P.rCall = p.rCall; if (P.rCall != call0) ryCallback (false);
    if (p.rHas)
    {
        rAlloc = true; int n = 0;
        for (int i = 0; i < Params::RY_MAX && i < p.rN; ++i)
        {
            const size_t k = (size_t) i;
            rPos[(size_t) n] = clampd (p.rPos[k], 0, 64); rMs[(size_t) n] = clampd (p.rMs[k], -120, 120); rVel[(size_t) n] = clampd (p.rVel[k], 0, 1.2);
            const double z = p.rZone[k]; rZone[(size_t) n] = z < 0 ? -1 : clampd (z, 0, 1); rKind[(size_t) n] = p.rKind[k] == 1 ? 1 : 0; ++n;
        }
        rN = n; rCycle = clampd (p.rCycle, 0.25, 64);
    }
    // GS: GHOST, and the micro offsets to +-1 s with the fingertip kind
    P.rGhost = clampd (p.rGhost, 0, 1); P.rGhLvl = clampd (p.rGhLvl, 0, 1); P.rGhFeel = clampd (p.rGhFeel, -40, 40);
    P.rGhDiv = (p.rGhDiv == 2 || p.rGhDiv == 3 || p.rGhDiv == 4 || p.rGhDiv == 6 || p.rGhDiv == 8) ? p.rGhDiv : 4;
    if (p.rHas && rAlloc) for (int i = 0; i < rN; ++i) { const size_t k = (size_t) i; rMs[k] = clampd (p.rMs[k], -1000, 1000); const int kk = p.rKind[k]; rKind[k] = kk == 1 || kk == 2 ? kk : 0; }
    // Q9
    P.rNote = p.rNote < 12 ? 12 : p.rNote > 96 ? 96 : p.rNote;
}

// ---------------- RY: the rhythm ----------------
bool Core::ryPlays() const { const auto& I = instruments()[(size_t) P.inst]; return P.rhythm && rN > 0 && ! I.hasBreath && I.core != 2; }

void Core::noteOnRy (uint64_t id, int note, double vel)
{
    if (! ryPlays()) { noteOnB (id, note, vel); return; }
    const bool first = ryHeld.empty();
    ryHeld.erase (std::remove_if (ryHeld.begin(), ryHeld.end(), [id] (const Held& h) { return h.id == id; }), ryHeld.end());
    if (ryHeld.size() < 32) ryHeld.push_back ({ id, note, clampd (vel, 1, 127) });
    ryNote = note; ryHasNote = true; ryKeyVel = clampd (vel, 1, 127) / 127;
    if (first)
    {
        ryRun = true; ryT0 = (double) t; ryQ.clear(); ryStopAfter = false;
        if ((double) t - mSyncT > 2 * sr) { mBeat = 0; ryBeat = 0; } else ryBeat = mBeat;
        ryNextCyc = std::floor (ryBeat / rCycle); if (ryBeat - ryNextCyc * rCycle > 1e-9) ryNextCyc++;
        ryDone = -1;
    }
}
void Core::noteOffRy (uint64_t id)
{
    if (std::any_of (ryHeld.begin(), ryHeld.end(), [id] (const Held& h) { return h.id == id; }))
    {
        ryHeld.erase (std::remove_if (ryHeld.begin(), ryHeld.end(), [id] (const Held& h) { return h.id == id; }), ryHeld.end());
        if (! ryHeld.empty()) { const auto& h = ryHeld.back(); ryNote = h.note; ryKeyVel = h.vel / 127; }
        else if (! ryCall) ryRun = false;
        return;
    }
    noteOffB (id);
}
void Core::panic() { elN = 0; ryHeld.clear(); ryRun = false; ryCall = 0; panicB(); }
int Core::activeRy() const { const int n = activeB(); return n > 0 ? n : ryRun || ryCall ? 1 : 0; }

// the CALLBACK: a rolling burst for 3.8 s, 9 -> 18 strokes a second, softer to full, the hands alternating centre and mid ring
void Core::ryCallback (bool stopAfter)
{
    if (! ryHasNote) return;
    ryCall = 1; ryCallT0 = (double) t; ryCallNext = (double) t; ryCallK = 0; ryStopAfter = stopAfter; ryRun = true;
}
double Core::ryRate() const { const double A = P.rAccel; if (! (A > 0)) return 1; const double u = std::fmod (((double) t - ryT0) / (A * 60 * sr), 1.0); return accel (u); }

// the strokes of the next cycle, as sample times (ms offsets and HUMAN included), in order
void Core::ryFillRy()
{
    const double inc = mInc * ryRate(), c = ryNextCyc; ryNextCyc += 1; const double hu = P.rHuman, base = c * rCycle;
    for (int i = 0; i < rN; ++i)
    {
        const size_t k = (size_t) i;
        const double hm = hu * 12 * (ryHash (i, c, 0x51) * 2 - 1), hv = 1 + hu * 0.1 * (ryHash (i, c, 0x52) * 2 - 1), hz = hu * 0.05 * (ryHash (i, c, 0x53) * 2 - 1);
        const double s = (double) t + (base + rPos[k] - ryBeat) / inc + (rMs[k] + hm) * sr / 1000;
        if (ryQ.size() < ryQ.capacity()) ryQ.push_back ({ jsRound (s), rVel[k] * hv, rZone[k] < 0 ? -1 : clampd (rZone[k] + hz, 0, 1), rKind[k] });
    }
    std::stable_sort (ryQ.begin(), ryQ.end(), [] (const Ev& a, const Ev& b) { return a.s < b.s; });
}
// GS: and GHOST fills the free slots of the grid with fingertips, different every cycle
void Core::ryFill()
{
    const double c = ryNextCyc; ryFillRy();
    if (! (P.rGhost > 0)) return;
    const double inc = mInc * ryRate(), base = c * rCycle; const int d = P.rGhDiv; const int n = (int) jsRound (rCycle * d); const double hu = P.rHuman;
    for (int k = 0; k < n; ++k)
    {
        const double pos = (double) k / d; bool busy = false;
        for (int i = 0; i < rN; ++i) if (std::abs (rPos[(size_t) i] - pos) < 0.5 / d && rKind[(size_t) i] != 2) { busy = true; break; }
        if (busy || ryHash (k, c, 0x61) >= P.rGhost) continue;
        const double lv = P.rGhLvl * (0.55 + 0.45 * ryHash (k, c, 0x62)), ms = P.rGhFeel + hu * 8 * (ryHash (k, c, 0x63) * 2 - 1), z = 0.78 + 0.18 * ryHash (k, c, 0x64);
        if (ryQ.size() < ryQ.capacity()) ryQ.push_back ({ jsRound ((double) t + (base + pos - ryBeat) / inc + ms * sr / 1000), lv, z, 2 });
    }
    std::stable_sort (ryQ.begin(), ryQ.end(), [] (const Ev& a, const Ev& b) { return a.s < b.s; });
}

// one stroke: the instrument's own strike of the held note, at that place and loudness; a muted one is damped by the hand at once
void Core::ryStrikeRy (double vel, double zone, int kind)
{
    const double kp = P.position; const int ke = P.excite, kh = P.hold; const bool kr = P.repeat;
    if (zone >= 0) P.position = zone; P.excite = Strike; P.hold = -1; P.repeat = false;
    noteOnB (RY_ID, ryNote, clampd (jsRound (127 * clampd (vel * (0.35 + 0.65 * ryKeyVel), 0, 1)), 1, 127));
    noteOffB (RY_ID);
    P.position = kp; P.excite = ke; P.hold = kh; P.repeat = kr;
    if (kind == 1) for (auto& v : voices) if (v.active && v.id == RY_ID) { v.chk = (int) jsRound (0.04 * sr); v.chkG = std::exp (std::log (0.08) / v.chk); }
}
// GS: a fingertip: the finger, near the edge, the ring hardly damped
void Core::ryStrikeGs (double vel, double zone, int kind)
{
    if (kind != 2) { ryStrikeRy (vel, zone, kind); return; }
    const int km = P.mallet; const double v01 = clampd (vel * (0.35 + 0.65 * ryKeyVel), 0, 1);
    P.mallet = 5; ryStrikeRy (vel, zone < 0 ? -1 : clampd (zone + (0.65 - v01) * 0.6, 0, 1), 0); P.mallet = km;
    for (auto& v : voices) if (v.active && v.id == RY_ID) { v.chk = std::max (1, (int) jsRound (0.002 * sr)); v.chkG = std::exp (std::log (0.93) / v.chk); }
}
// Q9: KICK ON CENTRE: LOW only under the strokes near the centre
void Core::ryStrike (double vel, double zone, int kind)
{
    if (! P.rLowC || zone < 0 || zone <= 0.2) { ryStrikeGs (vel, zone, kind); return; }
    const double la = P.lowAmt; P.lowAmt = 0; ryStrikeGs (vel, zone, kind); P.lowAmt = la;
}

// render, cut at each stroke (to the sample)
void Core::renderRy (float* L, float* R, int off2, int n)
{
    if (! ryRun || ! (rN > 0 || ryCall)) { renderB (L, R, off2, n); return; }
    if (! ryCall && P.rTimer > 0 && (double) t - ryT0 >= P.rTimer * 60 * sr) ryCallback (true);
    int pos = 0;
    while (pos < n)
    {
        if (ryCall)
        {
            const double el = ((double) t - ryCallT0) / sr;
            if (el >= 3.8)
            {
                ryCall = 0;
                if (ryStopAfter || ryHeld.empty()) { ryRun = false; renderB (L, R, off2 + pos, n - pos); return; }
                ryQ.clear(); ryBeat = mBeat; ryNextCyc = std::ceil (ryBeat / rCycle - 1e-9); continue;
            }
            const double k = ryCallNext - (double) t;
            if (k >= n - pos) { renderB (L, R, off2 + pos, n - pos); return; }
            if (k > 0) { renderB (L, R, off2 + pos, (int) k); pos += (int) k; }
            const double u = el / 3.8; const int j = ryCallK++;
            ryStrike (0.45 + 0.55 * u, (j & 1) ? 0.5 : 0.12, 0);
            ryCallNext = (double) t + std::max (16.0, jsRound (sr / (9 + 9 * u)));
            continue;
        }
        if (rN > 0 && (ryQ.empty() || ryQ.back().s < (double) t + (n - pos))) ryFill();
        const double nx = ! ryQ.empty() ? ryQ.front().s - (double) t : n;
        if (nx > 0) { const int k = (int) std::min (nx, (double) (n - pos)); renderB (L, R, off2 + pos, k); pos += k; ryBeat += k * mInc * ryRate(); if (pos >= n) break; continue; }
        const Ev e = ryQ.front(); ryQ.erase (ryQ.begin()); ryStrike (e.vel, e.zone, e.kind);
    }
    if (! (P.rAccel > 0) && (double) t - mSyncT < 2 * sr) ryBeat = mBeat;
}

// ---------------- EQ: ENHANCE as a bus for the breath and particle instruments ----------------
void Core::noteOnEq (uint64_t id, int note, double vel)
{
    noteOnRy (id, note, vel);
    const auto& I = instruments()[(size_t) P.inst]; const int m = lowMode (P);
    if (! isBus (I)) return;
    const double v01 = clampd (vel / 127, 0, 1);
    if (I.hasBreath) { for (const auto& v : voices) if (v.active && v.ba && ! (v.fade > 0)) { eqF = 440 * baExp2 ((v.semiT - 69) / 12); break; } }
    else eqF = noteHz (I, note);
    if (m == 1 || m == 2)
    {
        auto& T = eqT; eqHasT = true; const double sweep = m == 1 ? 12 : 24, dec = (m == 1 ? 0.7 : 0.28) * std::pow (2.0, (P.tail - 0.5) * 1.5);
        T.lowF = 0.5 * eqF / sr; T.lowSw = sweep * 0.05776226504666211; T.lowS = 1; T.lowSD = baExp (-1 / ((m == 1 ? 0.05 : 0.025) * sr)); T.lowD = baExp (-1 / (dec * sr));
        const double fo = 0.3 + 0.7 * P.force / 0.45;
        T.lowA = eqPeak (I.id) * (fo > 1.6 ? 1.6 : fo) * P.lowAmt * (m == 2 ? 0.75 : 0.55) * (0.35 + 0.65 * v01);   // the page's lowAt / lowAtN stay unset: no 1.5 ms ramp
        if (! (T.lowPh >= 0)) T.lowPh = 0; T.lowC = 0; T.lowR = 1;
    }
}
int Core::activeEq() const { const int n = activeRy(); return n > 0 ? n : eqBusy ? 1 : 0; }
void Core::renderEq (float* L, float* R, int off, int n)
{
    renderRy (L, R, off, n);
    const auto& I = instruments()[(size_t) P.inst];
    if (! isBus (I)) { eqBusy = 0; return; }
    const int m = lowMode (P); auto& T = eqT;
    const bool thump = eqHasT && T.lowA > 1e-6 && (m == 1 || m == 2), sub = m == 3, tail = I.hasBreath && P.tail != 0.5;
    if (! thump && ! sub && ! tail && ! eqRing) { eqBusy = 0; return; }
    int busy = 0;
    if (thump)
    {
        for (int i = off; i < off + n; ++i)
        {
            if ((T.lowC++ & 15) == 0) T.lowR = T.lowSw > 0 ? baExp (T.lowSw * T.lowS) : 1.0;
            T.lowS *= T.lowSD; T.lowPh += T.lowF * T.lowR; if (T.lowPh >= 1) T.lowPh -= 1;
            const double a = T.lowAt < T.lowAtN ? (double) (++T.lowAt) / T.lowAtN : 1.0;
            const double y = T.lowA * a * baSin (6.283185307179586 * T.lowPh); T.lowA *= T.lowD;
            L[i] = (float) ((double) L[i] + y); R[i] = (float) ((double) R[i] + y);
        }
        if (T.lowA > 1e-6) busy = 1;
    }
    if (sub)
    {
        double kh = eqF; for (const auto& v : voices) if (v.active && v.ba && ! (v.fade > 0)) { kh = 440 * baExp2 ((v.semi - 69) / 12); break; }
        const double f = kh * 0.5, aA = 1 - baExp (-1 / (0.005 * sr)), aR = 1 - baExp (-1 / (0.12 * sr)), g = P.lowAmt * (I.hasBreath ? 0.8 : 1.2);
        if (! (eqPh >= 0)) { eqPh = 0; eqE = 0; eqFs = f; }
        double e = eqE, ph = eqPh, fs = eqFs != 0 && eqFs == eqFs ? eqFs : f; const double fg = 1 - baExp (-1 / (0.02 * sr));
        for (int i = off; i < off + n; ++i)
        {
            const double x = 0.5 * (fabsf2 (L[i]) + fabsf2 (R[i])); e += (x > e ? aA : aR) * (x - e);
            fs += fg * (f - fs); ph += fs / sr; if (ph >= 1) ph -= 1; const double y = g * e * baSin (6.283185307179586 * ph);
            L[i] = (float) ((double) L[i] + y); R[i] = (float) ((double) R[i] + y);
        }
        eqE = e; eqPh = ph; eqFs = fs; if (e > 1e-5) busy = 1;
    }
    if (tail || eqRing)
    {
        if (! eqHasD)
        {
            for (int j = 0; j < 4; ++j) eqD[(size_t) j].assign ((size_t) std::ceil (TD[j] * sr / 48000) + 2, 0.0);
            eqW = { 0, 0, 0, 0 }; eqLp = { 0, 0, 0, 0 }; eqPk = 0; eqF2 = 0; eqG = 1; eqHasD = true;
        }
        const double tt = P.tail;
        if (tt > 0.5 || eqRing)
        {
            const double amt = tt > 0.5 ? (tt - 0.5) * 2 : 0, T60 = 0.3 + 3.7 * amt, mix = 0.5 * amt, lp = 0.35; double ring = 0;
            double fb[4]; for (int j = 0; j < 4; ++j) fb[j] = std::pow (10.0, -3 * (double) (eqD[(size_t) j].size() - 2) / sr / std::max (0.05, T60));
            for (int i = off; i < off + n; ++i)
            {
                const double x = amt > 0 ? 0.25 * ((double) L[i] + (double) R[i]) : 0; double yl = 0, yr = 0;
                for (int j = 0; j < 4; ++j)
                {
                    auto& d = eqD[(size_t) j]; const int len = (int) d.size() - 2, w = eqW[(size_t) j]; const double o = d[(size_t) w];
                    eqLp[(size_t) j] += lp * (o - eqLp[(size_t) j]); d[(size_t) w] = x + eqLp[(size_t) j] * fb[j]; eqW[(size_t) j] = w + 1 >= len ? 0 : w + 1;
                    if (j & 1) yr += o; else yl += o; const double a = o < 0 ? -o : o; if (a > ring) ring = a;
                }
                L[i] = (float) ((double) L[i] + mix * yl); R[i] = (float) ((double) R[i] + mix * yr);
            }
            eqRing = ring > 1e-6 ? 1 : 0; if (eqRing) busy = 1;
            if (! eqRing && ! (tt > 0.5)) { for (auto& d : eqD) std::fill (d.begin(), d.end(), 0.0); eqLp = { 0, 0, 0, 0 }; }
        }
        if (tt < 0.5)
        {
            const double amt = (0.5 - tt) * 2, pd = baExp (-1 / (0.6 * sr)), fa = 1 - baExp (-1 / (0.003 * sr)), fr = 1 - baExp (-1 / (0.04 * sr)), gs = 1 - baExp (-1 / (0.005 * sr));
            double pk = eqPk, e = eqF2, g = eqG;
            for (int i = off; i < off + n; ++i)
            {
                const double x = 0.5 * (fabsf2 (L[i]) + fabsf2 (R[i])); pk = x > pk ? x : pk * pd; e += (x > e ? fa : fr) * (x - e);
                const double th = 0.33 * pk, want = e < th && th > 1e-9 ? std::pow (e / th, 3 * amt) : 1; g += gs * (want - g);
                L[i] = (float) ((double) L[i] * g); R[i] = (float) ((double) R[i] * g);
            }
            eqPk = pk; eqF2 = e; eqG = g;
        }
    }
    eqBusy = busy;
}

// ---------------- Q9: RUN WITH SEQ (the outermost layer: the public methods) ----------------
namespace { inline bool seqRunP (const Params& P, int rN) { return P.rSeq && P.rhythm && rN > 0; } }
void Core::noteOn (uint64_t id, int note, double vel)
{
    if (seqRunP (P, rN) && id != SEQ_ID && ! instruments()[(size_t) P.inst].hasBreath) return;
    noteOnEq (id, note, vel);
}
void Core::noteOff (uint64_t id)
{
    if (seqRunP (P, rN) && id != SEQ_ID && ! instruments()[(size_t) P.inst].hasBreath) return;
    noteOffRy (id);
}
int Core::activeVoices() const
{
    const int n = activeEq(); return n > 0 ? n : seqRunP (P, rN) && (double) t - mSyncT < 1.25 * sr ? 1 : 0;
}
void Core::render (float* L, float* R, int off, int n)
{
    const bool held = std::any_of (ryHeld.begin(), ryHeld.end(), [] (const Held& h) { return h.id == SEQ_ID; });
    if (seqRunP (P, rN) && (double) t - mSyncT < 1.25 * sr) { if (! held) noteOnEq (SEQ_ID, P.rNote, 100); else if (ryNote != P.rNote) ryNote = P.rNote; }
    else if (held) noteOffRy (SEQ_ID);
    renderEq (L, R, off, n);
}
} // namespace mosaic::elements
