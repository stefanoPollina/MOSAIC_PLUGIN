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
    L.p.excite = e == "flam" ? Flam : e == "roll" ? Roll : e == "rub" ? Rub : e == "scrape" ? Scrape : e == "breathe" ? Breathe : Strike;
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
    return L;
}
}

struct ElementsHost::Impl
{
    double sr = 48000; std::unique_ptr<Core> core;
    std::mutex pendMx; bool pendNew = false; Lab pend; std::string lastJson = "\x01";
    Lab lab; bool started = false;
    double out = 0, outA = 0; long long panicAt = -1;   // the page's output gain (setTargetAtTime 20 ms) and its panic 200 ms after off
    struct Ev { long long frame; int type; uint32_t id; int note; double vel; bool on; };   // type 0 on, 1 off, 2 sustain, 3 wheel, 4 aftertouch, 5 bend (value in vel)
    double wheel = 0, touch = 0;
    std::vector<Ev> q;
    struct Recent { int note; uint32_t id; double t; }; std::array<Recent, 128> recent {}; std::vector<uint32_t> alias;
    std::array<float, 128> L {}, R {};
};

ElementsHost::ElementsHost() : d (std::make_unique<Impl>()) { d->q.reserve (512); d->alias.reserve (128); for (auto& r : d->recent) r = { -1, 0, -1e9 }; }
ElementsHost::~ElementsHost() = default;

void ElementsHost::prepare (double sampleRate)
{
    d->sr = sampleRate; d->core = std::make_unique<Core> (sampleRate, 0x5eed1234u); d->core->setParams (d->lab.p);
    d->outA = 1 - std::exp (-1 / (0.02 * sampleRate)); d->q.clear(); d->started = false;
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
    if (d->q.size() < 512) d->q.push_back ({ (long long) std::floor (time * d->sr + 0.5), 0, id, note, vel, false });
}
void ElementsHost::noteOff (uint32_t id, double time)
{
    auto it = std::find (d->alias.begin(), d->alias.end(), id);
    if (it != d->alias.end()) { d->alias.erase (it); return; }
    if (d->started && d->q.size() < 512) d->q.push_back ({ (long long) std::floor (time * d->sr + 0.5), 1, id, 0, 0, false });
}
void ElementsHost::modWheel (double v, double time) { if (d->q.size() < 512) d->q.push_back ({ (long long) std::floor (time * d->sr + 0.5), 3, 0, 0, v, false }); }
void ElementsHost::aftertouch (double v, double time) { if (d->q.size() < 512) d->q.push_back ({ (long long) std::floor (time * d->sr + 0.5), 4, 0, 0, v, false }); }
void ElementsHost::bend (double v, double time) { if (d->q.size() < 512) d->q.push_back ({ (long long) std::floor (time * d->sr + 0.5), 5, 0, 0, v, false }); }
void ElementsHost::sustain (bool on, double time) { if (d->started && d->q.size() < 512) d->q.push_back ({ (long long) std::floor (time * d->sr + 0.5), 2, 0, 0, 0, on }); }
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
            const bool was = D.lab.on; const double ch = D.lab.choke; D.lab = D.pend; D.pendNew = false;
            if (D.lab.choke >= 0 && ch >= 0 && D.lab.choke != ch) D.core->choke();
            D.core->setParams (D.lab.p);
            if (D.lab.on) D.started = true;
            if (was && ! D.lab.on) D.panicAt = frame + (long long) std::floor (0.2 * D.sr);
            if (D.lab.on) D.panicAt = -1;
        }
        D.pendMx.unlock();
    }
    solo = D.lab.on && D.lab.soloMode;
    if (! D.started) { voicesSounding = 0; return; }
    if (D.panicAt >= 0 && frame >= D.panicAt) { D.core->panic(); D.panicAt = -1; }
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
        else { (e.type == 3 ? D.wheel : D.touch) = std::max (0.0, std::min (1.0, e.vel)); D.core->setPressure (std::max (D.wheel, D.touch)); }
        ++used;
    }
    D.q.erase (D.q.begin(), D.q.begin() + (long) used);
    if (pos < 128)
    {
        if (D.core->activeVoices() == 0) std::fill (D.L.begin() + pos, D.L.end(), 0.f), std::fill (D.R.begin() + pos, D.R.end(), 0.f);
        else D.core->render (D.L.data(), D.R.data(), pos, 128 - pos);
    }
    voicesSounding = D.core->activeVoices();
    const double target = D.lab.on ? 1 : 0;
    if (D.out == 0 && target == 0) return;
    float* oL = D.lab.bus ? busL : dryL; float* oR = D.lab.bus ? busR : dryR;
    for (int i = 0; i < 128; ++i) { D.out += (target - D.out) * D.outA; oL[i] += (float) (D.L[(size_t) i] * D.out); oR[i] += (float) (D.R[(size_t) i] * D.out); }
    if (target == 0 && D.out < 1e-6) D.out = 0;
}
} // namespace mosaic
