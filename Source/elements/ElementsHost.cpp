// RESONANT ELEMENTS host: elements-controller.js (follow, A+B once, on / off fade, bus) and the page's AudioWorklet
// (events split at their sample) around ElementsCore.
#include "ElementsHost.h"
#include "../dsp/MiniJson.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace mosaic
{
using namespace elements;
namespace
{
struct Lab { bool on = false; int follow = 2; bool soloMode = true, bus = true; Params p; double choke = -1; };   // choke: the PADS view's CHOKE counter   // follow: 0 A, 1 B, 2 A+B
Lab parseLab (const std::string& s)
{
    Lab L; if (s.empty()) return L;
    const auto v = json::parse (s); if (! v.isObject()) return L;
    auto num = [&] (const char* k, double def, double lo, double hi) { const auto& x = v[k]; const double n = x.type == json::Value::Number ? x.num : def; return std::max (lo, std::min (hi, n == n ? n : 0.0)); };
    L.on = v["on"].truthy();
    L.choke = v["choke"].type == json::Value::Number ? v["choke"].num : -1;
    const auto f = v["follow"].strOr ("AB"); L.follow = f == "A" ? 0 : f == "B" ? 1 : 2;
    L.soloMode = v["mode"].strOr ("solo") != "blend";
    L.bus = ! (v["bus"].type == json::Value::Bool && ! v["bus"].b);
    const int i = instrumentIndex (v["inst"].strOr ("bowl")); L.p.inst = i < 0 ? 0 : i;
    const auto e = v["excite"].strOr ("strike");
    L.p.excite = e == "flam" ? Flam : e == "roll" ? Roll : e == "rub" ? Rub : e == "scrape" ? Scrape : e == "breathe" ? Breathe
        : e == "blow" ? Blow : e == "swell" ? Swell : e == "sigh" ? Sigh : e == "pulse" ? Pulse : e == "cascade" ? Cascade : Strike;
    const auto m = v["mallet"].strOr ("auto");
    L.p.mallet = m == "felt" ? 1 : m == "rubber" ? 2 : m == "wood" ? 3 : m == "hand" ? 4 : m == "finger" ? 5 : 0;
    L.p.force = num ("force", 0.45, 0, 1); L.p.rate = num ("rate", 0.5, 0, 1); L.p.octave = (int) std::floor (num ("octave", 0, -3, 2) + 0.5);
    L.p.size = num ("size", 0.5, 0, 1); L.p.material = num ("material", 0.7, 0, 1); L.p.decay = num ("decay", 0.6, 0, 1);
    L.p.position = num ("position", 0.5, 0, 1); L.p.damp = num ("damp", 0, 0, 1); L.p.beat = num ("beat", 0.5, 0, 1); L.p.water = num ("water", 0, 0, 1);
    const auto hd = v["hold"].strOr ("auto");
    L.p.hold = hd == "none" ? -1 : hd == "roll" ? Roll : hd == "rub" ? Rub : hd == "scrape" ? Scrape : hd == "breathe" ? Breathe : -2;
    L.p.repeat = ! (v["repeat"].type == json::Value::Bool && ! v["repeat"].b);
    L.p.level = num ("level", 0.8, 0, 1.5);
    L.p.cutoff = num ("cutoff", 1, 0, 1); L.p.reso = num ("reso", 0, 0, 1);
    L.p.holdT = num ("holdT", 0.5, 0.1, 2); L.p.repeatT = num ("repeatT", 0.2, 0.05, 0.5); L.p.pressDepth = num ("pressDepth", 1, 0, 2); L.p.bendDepth = num ("bendDepth", 1, 0, 2); L.p.voices = (int) std::max (1.0, std::min (8.0, std::floor (num ("voices", 6, 1, 8) + 0.5)));
    // BREATH & AIR (trial 57)
    L.p.air = num ("air", 0.5, 0, 1); L.p.overblow = num ("overblow", 0.5, 0, 1); L.p.vibrato = num ("vibrato", 0.2, 0, 1); L.p.vowel = num ("vowel", 0.35, 0, 1); L.p.growl = num ("growl", 0, 0, 1);
    L.p.snap = v["snap"].truthy(); L.p.tonic = (int) std::floor (num ("tonic", -1, -1, 11) + 0.5);
    // DRUMS & VOICING (trial 61): BRIGHT, CONDITIONS, ENHANCE, the drone flutes
    L.p.bright = v["bright"].truthy(); L.p.heat = num ("heat", 0.5, 0, 1); L.p.wet = num ("wet", 0.5, 0, 1); L.p.hide = num ("hide", 0.4, 0, 1); L.p.fur = v["fur"].truthy();
    { const auto b = v["back"].strOr ("none"); L.p.back = b == "brace" ? 1 : b == "lacing" ? 2 : b == "rattle" ? 3 : 0; }
    { const auto lo = v["low"].strOr ("off"); L.p.low = lo == "808" ? 1 : lo == "kick" ? 2 : lo == "sub" ? 3 : lo == "bass" ? 4 : 0; }
    L.p.lowAmt = num ("lowAmt", 0.5, 0, 1); L.p.skin = num ("skin", 0.5, 0, 1); L.p.presence = num ("presence", 0.5, 0, 1); L.p.warmth = num ("warmth", 0, 0, 1); L.p.tail = num ("tail", 0.5, 0, 1);
    { auto dr = [&] (const char* k, int def) { const auto d = v[k].strOr (""); return d == "off" ? 0 : d == "tonic" ? 1 : d == "oct" ? 2 : d == "fifth" ? 3 : def; };
      L.p.drone1 = dr ("drone1", 1); L.p.drone2 = dr ("drone2", 3); L.p.droneLvl = num ("droneLvl", 0.7, 0, 1.5); }
    // BREATH PHRASES (trial 59): the phrase as the page read it (elementsLab carries the arrays)
    L.p.mouth = v["mouth"].truthy(); L.p.human = num ("human", 0.5, 0, 1); L.p.mCycle = num ("mCycle", 4, 0.25, 64);
    {
        const auto& P = v["mPos"]; const auto& Dd = v["mDur"]; const auto& C = v["mCode"];
        auto at = [] (const json::Value& a, size_t i, double d) { return a.isArray() && i < a.arr.size() && a.arr[i].type == json::Value::Number ? a.arr[i].num : d; };
        int n = 0;
        if (P.isArray() && Dd.isArray() && C.isArray())
            for (size_t i = 0; i < 32 && i < P.arr.size(); ++i, ++n)
            {
                L.p.mPos[i] = at (P, i, 0); L.p.mDur[i] = at (Dd, i, 0.25); L.p.mCode[i] = (int) std::floor (at (C, i, 0) + 0.5);
                L.p.mVel[i] = at (v["mVel"], i, 0.85); L.p.mGl[i] = at (v["mGl"], i, 0.02); L.p.mVox[i] = at (v["mVox"], i, -99); L.p.mBend[i] = at (v["mBend"], i, 0);
            }
        L.p.mN = n;
    }
    // RHYTHMS (trials 63, 64, 69): the rhythm as the page read it (elementsLab carries the arrays), GHOST, RUN WITH SEQ, KICK ON CENTRE
    L.p.rhythm = v["rhythm"].truthy(); L.p.rHuman = num ("rHuman", 0.3, 0, 1); L.p.rAccel = num ("rAccel", 0, 0, 60); L.p.rTimer = num ("rTimer", 0, 0, 120);
    { const auto& c = v["rCall"]; L.p.rCall = c.type == json::Value::Number && c.num == c.num ? c.num : 0; }
    L.p.rCycle = num ("rCycle", 1, 0.25, 64);
    {
        const auto& P = v["rPos"]; const auto& M = v["rMs"]; const auto& V = v["rVel"]; const auto& Z = v["rZone"]; const auto& K = v["rKind"];
        auto at = [] (const json::Value& a, size_t i, double d) { return a.isArray() && i < a.arr.size() && a.arr[i].type == json::Value::Number && a.arr[i].num == a.arr[i].num ? a.arr[i].num : d; };
        L.p.rHas = P.isArray() && M.isArray() && V.isArray() && Z.isArray() && K.isArray(); int n = 0;
        if (L.p.rHas)
            for (size_t i = 0; i < (size_t) Params::RY_MAX && i < P.arr.size(); ++i, ++n)
            {
                L.p.rPos[i] = at (P, i, 0); L.p.rMs[i] = at (M, i, 0); L.p.rVel[i] = at (V, i, 0.72); L.p.rZone[i] = at (Z, i, -1);
                L.p.rKind[i] = (int) std::floor (at (K, i, 0) + 0.5);
            }
        L.p.rN = n;
    }
    L.p.rGhost = num ("rGhost", 0, 0, 1); L.p.rGhLvl = num ("rGhLvl", 0.25, 0, 1); L.p.rGhFeel = num ("rGhFeel", 0, -40, 40);
    { const int dv = (int) num ("rGhDiv", 4, 0, 99); L.p.rGhDiv = dv; }
    // THE CHAMBER (trials 85, 86), LANES (87), MACROS (88)
    L.p.tract = v["tract"].truthy(); L.p.duo = v["duo"].truthy();
    L.p.tension = num ("tension", 0.5, 0, 1); L.p.tongue = num ("tongue", 0.5, 0, 1); L.p.glottis = num ("glottis", 0.5, 0, 1); L.p.cheek = num ("cheek", 0.5, 0, 1);
    L.p.flare = num ("flare", 0, 0, 1); L.p.glue = num ("glue", 0, 0, 1); L.p.vInt = (int) std::floor (num ("vInt", 0, 0, 3) + 0.5);
    L.p.pgMouth = num ("pgMouth", 0, 0, 1); L.p.pgFeel = num ("pgFeel", 0, 0, 1);
    L.p.mPulse = num ("mPulse", 0.5, 0, 1); L.p.mFeel = num ("mFeel", 0.5, 0, 1); L.p.mChamber = num ("mChamber", 0.5, 0, 1); L.p.mBreath = num ("mBreath", 0.5, 0, 1);
    L.p.mVoice = num ("mVoice", 0.5, 0, 1); L.p.mSpace = num ("mSpace", 0.5, 0, 1);
    L.p.rSeq = v["rSeq"].truthy(); L.p.rLowC = v["rLowC"].truthy(); L.p.rNote = (int) std::floor (num ("rNote", 40, 12, 96) + 0.5);
    return L;
}
}

struct ElementsHost::Impl
{
    double sr = 48000; std::unique_ptr<Core> core;
    std::mutex pendMx; bool pendNew = false; Lab pend; std::string lastJson = "\x01";
    Lab lab; bool started = false;
    double out = 0, outA = 0; long long panicAt = -1;   // the page's output gain (setTargetAtTime 20 ms) and its panic 200 ms after off
    const float* lanes[8] {}; bool lanesSet = false; std::array<float, 128> gq {};   // trial 87: the synth's lanes 4-10 and the gate (its output 2)
    struct Ev { long long frame; int type; uint32_t id; int note; double vel; bool on; };   // type 8: DUO's line (layer in note); type 0 on, 1 off, 2 sustain, 3 wheel, 4 aftertouch, 5 bend, 6 CC2 breath, 7 mouth sync (value in vel)
    double wheel = 0, touch = 0, breathCC = 0;
    std::vector<Ev> q;
    struct Recent { int note; uint32_t id; double t; }; std::array<Recent, 128> recent {}; std::vector<uint32_t> alias;
    std::array<float, 128> L {}, R {};
    double bpm = 120, anchor = -1; std::atomic<double> tempo { 120 };   // the SEQ's tempo and where its current run started (the rhythmic mouth)
    std::array<double, 10> mod {}; bool modOn = false; std::array<float, 1024> win {}; int winPos = 0; double lvlFall = 0.99;
    Params modded() const
    {
        Params p = lab.p; p.bpm = bpm; double* k[10] = { &p.force, &p.position, &p.damp, &p.water, &p.cutoff, &p.reso, &p.material, &p.size, &p.decay, &p.beat };
        for (int i = 0; i < 10; ++i) if (mod[(size_t) i] != 0) *k[i] = std::max (0.0, std::min (1.0, *k[i] + mod[(size_t) i]));
        return p;
    }
};

ElementsHost::ElementsHost() : d (std::make_unique<Impl>()) { d->q.reserve (512); d->alias.reserve (128); for (auto& r : d->recent) r = { -1, 0, -1e9 }; }
ElementsHost::~ElementsHost() = default;

void ElementsHost::prepare (double sampleRate)
{
    d->sr = sampleRate; d->core = std::make_unique<Core> (sampleRate, 0x5eed1234u); d->core->setParams (d->lab.p);
    d->outA = 1 - std::exp (-1 / (0.02 * sampleRate)); d->q.clear(); d->started = false;
    d->lvlFall = std::pow (0.9, 128 / (0.016 * sampleRate));   // the page: x0.9 every 16 ms
}

void ElementsHost::setPatch (const std::string& json)
{
    std::lock_guard<std::mutex> l (d->pendMx);
    if (json == d->lastJson) return;
    d->lastJson = json; d->pend = parseLab (json == "null" ? std::string() : json); d->pendNew = true;
}

void ElementsHost::noteOn (uint32_t id, int note, double vel, int layer, double time)
{
    const auto& L = d->lab;
    if (! L.on || (L.follow != 2 && L.follow != layer) || note < 0 || note > 127) return;
    auto& r = d->recent[(size_t) note];
    if (r.note == note && std::abs (r.t - time) < 0.004 && r.id != id) { if (d->alias.size() < 128) d->alias.push_back (id); return; }   // the other layer's copy of the key
    r = { note, id, time };
    const long long f = (long long) std::floor (time * d->sr + 0.5);
    if (d->q.size() < 511) { d->q.push_back ({ f, 8, 0, layer == 1 ? 1 : 0, 0, false }); d->q.push_back ({ f, 0, id, note, vel, false }); }   // the page posts 'line' then 'on'
}
void ElementsHost::setLanes (const float* const* ch8)
{
    d->lanesSet = ch8 != nullptr; for (int c = 0; c < 8; ++c) d->lanes[c] = ch8 ? ch8[c] : nullptr;
}
void ElementsHost::noteOff (uint32_t id, double time)
{
    auto it = std::find (d->alias.begin(), d->alias.end(), id);
    if (it != d->alias.end()) { d->alias.erase (it); return; }
    if (d->started && d->q.size() < 512) d->q.push_back ({ (long long) std::floor (time * d->sr + 0.5), 1, id, 0, 0, false });
}
void ElementsHost::modWheel (double v, double time) { if (d->q.size() < 512) d->q.push_back ({ (long long) std::floor (time * d->sr + 0.5), 3, 0, 0, v, false }); }
void ElementsHost::aftertouch (double v, double time) { if (d->q.size() < 512) d->q.push_back ({ (long long) std::floor (time * d->sr + 0.5), 4, 0, 0, v, false }); }
void ElementsHost::setTempo (double b) { d->tempo = b > 0 ? b : 120; }
void ElementsHost::seqClock (double anchor) { d->anchor = anchor; }
// every SEQ step (its gate): at a downbeat the engine learns which beat it is, at that sample (the page's elements-controller.js seqStep)
void ElementsHost::seqStep (double time)
{
    auto& D = *d; if (! D.lab.on || (! D.lab.p.mouth && ! D.lab.p.rhythm) || ! (D.anchor > 0)) return;   // trial 63: the rhythm locks to it too
    const double beat = (time - D.anchor) * D.bpm / 60, r = std::floor (beat + 0.5);
    if (r >= 0 && std::abs (beat - r) < 0.02 && D.q.size() < 512) D.q.push_back ({ (long long) std::floor (time * D.sr + 0.5), 7, 0, 0, r, false });
}
void ElementsHost::breath (double v, double time) { if (d->q.size() < 512) d->q.push_back ({ (long long) std::floor (time * d->sr + 0.5), 6, 0, 0, v, false }); }
void ElementsHost::bend (double v, double time) { if (d->q.size() < 512) d->q.push_back ({ (long long) std::floor (time * d->sr + 0.5), 5, 0, 0, v, false }); }
void ElementsHost::sustain (bool on, double time) { if (d->started && d->q.size() < 512) d->q.push_back ({ (long long) std::floor (time * d->sr + 0.5), 2, 0, 0, 0, on }); }
void ElementsHost::setMod (const double* off)
{
    auto& D = *d; bool changed = false, any = false;
    for (int i = 0; i < 10; ++i) { const double v = off ? off[i] : 0; if (std::abs (v - D.mod[(size_t) i]) > 1e-4) changed = true; any = any || v != 0; }
    if (! changed) return;
    for (int i = 0; i < 10; ++i) D.mod[(size_t) i] = off ? off[i] : 0;
    D.modOn = any; if (D.core) D.core->setParams (D.modded());
}

void ElementsHost::panic()
{
    for (auto& r : d->recent) r = { -1, 0, -1e9 };
    d->alias.clear(); d->q.clear(); if (d->core) d->core->panic();
}

void ElementsHost::process (float* busL, float* busR, float* dryL, float* dryR, long long frame)
{
    auto& D = *d; if (! D.core) return;
    if (D.pendMx.try_lock())
    {
        if (D.pendNew)
        {
            const bool was = D.lab.on; const double ch = D.lab.choke; D.lab = D.pend; D.pendNew = false; D.lab.p.bpm = D.bpm;
            if (D.lab.choke >= 0 && ch >= 0 && D.lab.choke != ch) D.core->choke();
            D.core->setParams (D.modOn ? D.modded() : D.lab.p);
            if (D.lab.on) D.started = true;
            if (was && ! D.lab.on) D.panicAt = frame + (long long) std::floor (0.2 * D.sr);
            if (D.lab.on) D.panicAt = -1;
        }
        D.pendMx.unlock();
    }
    { const double tb = D.tempo.load(); if (tb != D.bpm) { D.bpm = tb; D.lab.p.bpm = tb; D.core->setParams (D.modOn ? D.modded() : D.lab.p); } }
    solo = D.lab.on && D.lab.soloMode;
    if (! D.started) { voicesSounding = 0; return; }
    if (D.panicAt >= 0 && frame >= D.panicAt) { D.core->panic(); D.panicAt = -1; }
    D.core->elIn (D.lanesSet ? D.lanes : nullptr, D.lanesSet ? 8 : 0, 128);   // the page: the worklet's input 0 at the top of each quantum
    std::stable_sort (D.q.begin(), D.q.end(), [] (const Impl::Ev& a, const Impl::Ev& b) { return a.frame < b.frame; });
    int pos = 0; size_t used = 0;
    while (used < D.q.size())
    {
        const auto& e = D.q[used];
        const long long at = e.frame - frame; if (at >= 128) break;
        const int k = (int) std::max<long long> (pos, at);
        if (k > pos) { D.core->render (D.L.data(), D.R.data(), pos, k - pos); pos = k; }
        if (e.type == 0) D.core->noteOn (e.id, e.note, e.vel); else if (e.type == 1) D.core->noteOff (e.id); else if (e.type == 2) D.core->sustain (e.on);
        else if (e.type == 5) D.core->setBend (e.vel);
        else if (e.type == 7) D.core->mouthSync (e.vel);
        else if (e.type == 8) D.core->curLine = e.note;
        else { (e.type == 3 ? D.wheel : e.type == 6 ? D.breathCC : D.touch) = std::max (0.0, std::min (1.0, e.vel)); D.core->setPressureExpr (std::max (std::max (D.wheel, D.touch), D.breathCC)); }
        ++used;
    }
    D.q.erase (D.q.begin(), D.q.begin() + (long) used);
    if (pos < 128)
    {
        if (D.core->activeVoices() == 0) { std::fill (D.L.begin() + pos, D.L.end(), 0.f); std::fill (D.R.begin() + pos, D.R.end(), 0.f); D.core->idle (128 - pos); }
        else D.core->render (D.L.data(), D.R.data(), pos, 128 - pos);
    }
    if (D.lanesSet && D.lanes[7] != nullptr) { std::copy (D.lanes[7], D.lanes[7] + 128, D.gq.begin()); D.core->elGate (D.L.data(), D.R.data(), 128, D.gq.data()); }   // the PULSE GATE
    voicesSounding = D.core->activeVoices();
    // EL LEVEL: the peak of the last 1024 samples (the page's analyser window), falling x0.9 per 16 ms
    { float pk = 0; for (int i = 0; i < 128; ++i) { D.win[(size_t) D.winPos] = std::max (std::abs (D.L[(size_t) i]), std::abs (D.R[(size_t) i])); D.winPos = (D.winPos + 1) & 1023; }
      for (float x : D.win) pk = std::max (pk, x); const double p = std::min (1.0, (double) pk); lvl = p > lvl ? p : lvl * D.lvlFall; }
    const double target = D.lab.on ? 1 : 0;
    if (D.out == 0 && target == 0) return;
    float* oL = D.lab.bus ? busL : dryL; float* oR = D.lab.bus ? busR : dryR;
    for (int i = 0; i < 128; ++i) { D.out += (target - D.out) * D.outA; oL[i] += (float) (D.L[(size_t) i] * D.out); oR[i] += (float) (D.R[(size_t) i] * D.out); }
    if (target == 0 && D.out < 1e-6) D.out = 0;
}
} // namespace mosaic
