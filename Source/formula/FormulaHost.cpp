/* The page's Formula engine (initFormulaLab: applyLab, sync, startNote, endNote, mapKey, follows, trajRates, route) around
   the converted voices. Every jsrt call happens under one process-wide lock: the converted code shares its interned names and
   caches between instances. */
#include "FormulaHost.h"
#include "FormulaRuntime.h"
#include "FormulaTemporal.h"
#include <algorithm>
#include <cstring>
#include <regex>

namespace mosaic
{
using jsrt::V;
namespace
{
std::mutex& jsLock() { static std::mutex m; return m; }
void ensureGlobals()   // once per process, under jsLock
{
    static bool done = false;
    if (! done) { flab::initGlobals(); done = true; }
}
// A Lab's closures hold the Lab itself (self), so a dropped voice would never be freed: empty it and its port first
void dispose (const V& lab)
{
    static const int K_port = jsrt::sid ("port");
    std::vector<std::pair<int, V>> keep;
    if (auto* o = jsrt::asObj (lab))
    {
        if (auto* port = jsrt::asObj (o->get (K_port))) { keep.swap (port->p); port->idx.reset(); keep.clear(); }
        keep.swap (o->p); o->idx.reset();
    }
}
const V& temporalTable() { static V t = jsrt::jsonToV (kFormulaTemporalJson); return t; }
bool isTemporal (const V& f)
{
    static V fn = flab::getGlobal ("isTemporal");
    return jsrt::truthy (jsrt::call (fn, V(), { f }));
}
// trajRates(m): a temporal formula that writes its own rates in, e.g. fract(t*0.2)
void trajRates (const V& expr, double& fixedMacro, double& fixedGrain)
{
    static const std::regex re (R"(fract\(\s*t\s*\*\s*([0-9.]+)\s*\))");
    const std::string s = jsrt::toStr (expr); std::vector<double> rs;
    for (auto it = std::sregex_iterator (s.begin(), s.end(), re); it != std::sregex_iterator(); ++it)
    { const double x = jsrt::strToNum ((*it)[1].str()); if (x > 0) rs.push_back (x); }
    fixedMacro = 0; fixedGrain = 0;
    if (rs.empty()) return;
    const double mn = *std::min_element (rs.begin(), rs.end()), mx = *std::max_element (rs.begin(), rs.end());
    fixedMacro = mn < 1 ? 1 / mn : 0; fixedGrain = mx >= 5 ? mx : 0;
}
}

struct FormulaHost::Impl
{
    double sr = 48000;
    // the patch, handed from the message thread
    std::mutex pendMx; bool pendNew = false; std::string pendJson, pendName; double pendBpm = 120; int pendKey = 24;
    std::string lastJson = "\x01", lastName;
    // the page's FE and controls
    bool on = false, blend = false, bus = false, keysAbs = false; std::string follow = "A"; int nVoices = 1;
    double volume = 0.25, root = 48, inversion = 0, psySeed = 0, bpm = 120; int keyBase = 24; bool dry = false;
    V rack, audition = V::str ("Performance"), wave = V::str ("sine"), mix = V::str ("lab"), psyPat = V::null();
    long long reset = 0, clock = 0, frames = 0;
    struct Voice { V lab, L, R, out, in; int note = -1; uint32_t id = 0; long long reset = 0, t = 0; bool hasId = false; };
    std::vector<Voice> voices;
    wa::Param gain; wa::Compressor lim; bool limReady = false;
    float mixL[128] {}, mixR[128] {};

    Voice makeVoice()
    {
        Voice v; v.lab = flab::newLab(); v.L = jsrt::f32 (128); v.R = jsrt::f32 (128); v.out = jsrt::arr ({ jsrt::arr ({ v.L, v.R }) }); v.in = jsrt::arr();
        return v;
    }
    void ensureVoices()
    {
        while ((int) voices.size() < nVoices) voices.push_back (makeVoice());
        while ((int) voices.size() > nVoices) { dispose (voices.back().lab); voices.pop_back(); }
    }
    void post (Voice& v, const V& msg)
    {
        static const int K_port = jsrt::sid ("port"), K_onmessage = jsrt::sid ("onmessage"), K_data = jsrt::sid ("data");
        const V port = jsrt::getS (v.lab, K_port);
        jsrt::call (jsrt::getS (port, K_onmessage), port, { jsrt_mkobj ({ { K_data, msg } }) });
    }
    // sync(): every voice gets the shared settings plus its own note and reset
    void sync()
    {
        static const int K_f = jsrt::sid ("f"), K_expression = jsrt::sid ("expression"), K_fixedMacro = jsrt::sid ("fixedMacro"), K_fixedGrain = jsrt::sid ("fixedGrain");
        std::vector<V> rk;
        for (auto& m : jsrt::iterate (rack))
        {
            V o = jsrt::obj(); if (auto* src = jsrt::asObj (m)) for (auto& e : src->p) jsrt::setS (o, e.first, e.second);   // {...m}
            const V f = jsrt::getS (m, K_f); V expr;
            if (isTemporal (f)) { expr = jsrt::getS (m, K_expression); if (expr.isNullish()) expr = jsrt::get (temporalTable(), f); }
            jsrt::setS (o, K_expression, expr);
            double fm = 0, fg = 0; if (isTemporal (f)) trajRates (expr, fm, fg);
            jsrt::setS (o, K_fixedMacro, V (fm)); jsrt::setS (o, K_fixedGrain, V (fg));
            rk.push_back (o);
        }
        const V rackMsg = jsrt::arr (std::move (rk));
        for (auto& v : voices)
        {
            const V msg = jsrt_mkobj ({ { jsrt::sid ("rack"), rackMsg }, { jsrt::sid ("audition"), audition }, { jsrt::sid ("bpm"), V (std::max (40.0, std::min (220.0, bpm))) },
                                        { jsrt::sid ("wave"), wave }, { jsrt::sid ("inversion"), V (inversion) }, { jsrt::sid ("mix"), mix }, { jsrt::sid ("psyPat"), psyPat },
                                        { jsrt::sid ("psySeed"), V (psySeed) }, { jsrt::sid ("dry"), V (dry) },
                                        { jsrt::sid ("note"), v.note < 0 ? V::null() : V ((double) v.note) }, { jsrt::sid ("reset"), V ((double) (reset * 64 + v.reset)) } });
            post (v, msg);
        }
        gain.setTarget (on ? volume : 0, 0.03, sr);
    }
    // applyLab(a), and the live changes the page makes between presets
    void applyPatch (const std::string& json, double newBpm, int newKey, const std::string& name)
    {
        const bool bpmChanged = newBpm != bpm; bpm = newBpm; keyBase = newKey;
        if (json == lastJson) { if (bpmChanged && ! voices.empty()) sync(); return; }
        lastJson = json;
        if (json.empty())
        {   // a patch without Formula: off (the page switches off what a preset switched on)
            if (on) { on = false; for (auto& v : voices) { v.note = -1; v.hasId = false; } if (! voices.empty()) sync(); }
            gain.setTarget (0, 0.03, sr); return;
        }
        const V a = jsrt::jsonToV (json);
        auto g = [&] (const char* k) { return jsrt::getS (a, jsrt::sid (k)); };
        const bool wasOn = on;
        on = jsrt::truthy (g ("on"));
        { const std::string f = jsrt::toStr (g ("follow")); follow = (f == "A" || f == "B" || f == "A+B") ? f : "A"; }
        blend = jsrt::toStr (g ("mode")) == "blend";
        { const double n = jsrt::num (g ("voices")); nVoices = (n == 1 || n == 2 || n == 4 || n == 6 || n == 8) ? (int) n : 1; }
        bus = jsrt::truthy (g ("bus")); keysAbs = jsrt::toStr (g ("keys")) == "abs";
        const V rk = g ("rack");
        if (auto* ar = jsrt::asArr (rk))
        {
            bool ok = ! ar->a.empty() && ar->a.size() <= 8;
            for (auto& m : ar->a) { const V f = jsrt::getS (m, jsrt::sid ("f")); if (! (f.isNum() && f.n == std::floor (f.n) && f.n >= 0 && f.n < kFormulaSounds)) ok = false; }
            if (ok) rack = rk;
        }
        for (const char* k : { "audition", "wave", "mix" }) { const V x = g (k); if (! x.isNullish()) { if (! std::strcmp (k, "audition")) audition = x; else if (! std::strcmp (k, "wave")) wave = x; else mix = x; } }
        { const double x = jsrt::num (g ("inversion")); inversion = std::isfinite (x) ? x : 0; }
        { const double x = jsrt::num (g ("volume")); if (std::isfinite (x)) volume = x; }
        dry = jsrt::truthy (g ("dry"));
        { const double x = jsrt::num (g ("root")); if (std::isfinite (x)) root = x; }
        { const V p = g ("psyPat"); psyPat = jsrt::asArr (p) ? p : V::null(); }
        { const double x = jsrt::num (g ("psySeed")); psySeed = jsrt_truthyN (x) ? x : 0; }
        // a new preset clears Formula's notes (applyLab); a change made on Formula's page keeps them (sync only)
        if (name != lastName || on != wasOn) { lastName = name; for (auto& v : voices) { v.note = -1; v.hasId = false; } reset++; }
        ensureVoices(); sync();
    }
    static constexpr int kFormulaSounds = 1059;
};

FormulaHost::FormulaHost() : d (std::make_unique<Impl>()) {}
FormulaHost::~FormulaHost() { std::lock_guard<std::mutex> g (jsLock()); for (auto& v : d->voices) dispose (v.lab); d.reset(); }

void FormulaHost::prepare (double sampleRate)
{
    std::lock_guard<std::mutex> g (jsLock());
    flab::flab_sampleRate = sampleRate; ensureGlobals();
    d->sr = sampleRate; for (auto& v : d->voices) dispose (v.lab); d->voices.clear();   // the voices' delay lines are sized from the sample rate
    d->gain.init (0); d->lim.prepare (sampleRate);
    d->lim.threshold.init (-3); d->lim.knee.init (0); d->lim.ratio.init (20); d->lim.attack.init (0.002); d->lim.release.init (0.12);
    if (d->lastJson != "\x01") { const std::string j = d->lastJson; d->lastJson = "\x01"; d->lastName.clear(); d->applyPatch (j, d->bpm, d->keyBase, d->lastName); }
}

void FormulaHost::setPatch (const std::string& json, double bpm, int keyBase, const std::string& name)
{
    std::lock_guard<std::mutex> g (d->pendMx); d->pendJson = json; d->pendName = name; d->pendBpm = bpm; d->pendKey = keyBase; d->pendNew = true;
}

void FormulaHost::noteOn (uint32_t id, int note, int layer)
{
    if (! d->on || d->voices.empty()) return;
    const char* L = layer ? "B" : "A";
    if (! (d->follow == "A+B" || d->follow == L)) return;   // follows(layer)
    std::lock_guard<std::mutex> g (jsLock());
    flab::flab_sampleRate = d->sr;
    Impl::Voice* v = nullptr;
    for (auto& x : d->voices) if (x.note < 0) { v = &x; break; }
    if (! v) { v = &d->voices[0]; for (auto& x : d->voices) if (x.t < v->t) v = &x; }
    v->note = d->keysAbs ? note : (int) (d->root + (note - d->keyBase));   // mapKey(n)
    v->id = id; v->hasId = true; v->reset++; v->t = ++d->clock;
    d->sync();
}

void FormulaHost::noteOff (uint32_t id)
{
    for (auto& v : d->voices)
        if (v.hasId && v.id == id)
        {
            std::lock_guard<std::mutex> g (jsLock()); flab::flab_sampleRate = d->sr;
            v.note = -1; v.hasId = false; d->sync(); return;
        }
}

void FormulaHost::panic()
{
    if (d->voices.empty()) return;
    std::lock_guard<std::mutex> g (jsLock()); flab::flab_sampleRate = d->sr;
    for (auto& v : d->voices) { v.note = -1; v.hasId = false; }
    d->sync();
}

void FormulaHost::process (float* busL, float* busR, float* dryL, float* dryR)
{
    {
        std::unique_lock<std::mutex> pl (d->pendMx, std::try_to_lock);
        if (pl.owns_lock() && d->pendNew)
        {
            const std::string j = std::move (d->pendJson), nm = std::move (d->pendName); const double b = d->pendBpm; const int k = d->pendKey; d->pendNew = false; pl.unlock();
            std::lock_guard<std::mutex> g (jsLock()); flab::flab_sampleRate = d->sr; d->applyPatch (j, b, k, nm);
        }
    }
    solo.store (d->on && ! d->blend && ! d->voices.empty());
    int sounding = 0; for (auto& v : d->voices) if (v.note >= 0) ++sounding;
    voicesSounding.store (sounding);
    const long long at = d->frames; d->frames += 128; (void) at;
    if (d->voices.empty() || (! d->gain.moving && d->gain.v == 0 && ! d->on)) return;
    std::fill (d->mixL, d->mixL + 128, 0.f); std::fill (d->mixR, d->mixR + 128, 0.f);
    {
        std::lock_guard<std::mutex> g (jsLock()); flab::flab_sampleRate = d->sr; flab::flab_currentTime = d->frames / d->sr;
        static const int K_process = jsrt::sid ("process");
        for (auto& v : d->voices)
        {
            jsrt::callMethod (v.lab, K_process, { v.in, v.out });
            const auto* l = jsrt::asF32 (v.L); const auto* r = jsrt::asF32 (v.R);
            for (int i = 0; i < 128; ++i) { d->mixL[i] += l->a[(size_t) i]; d->mixR[i] += r->a[(size_t) i]; }
        }
    }
    // master (VOLUME) -> x3 -> the page's limiter (threshold -3 dB, ratio 20, 2 ms / 120 ms)
    d->lim.quantumStart (128);
    float* oL = d->bus ? busL : dryL; float* oR = d->bus ? busR : dryR;
    for (int i = 0; i < 128; ++i)
    {
        const float gv = (float) d->gain.next();
        float l = d->mixL[i] * gv * 3.f, r = d->mixR[i] * gv * 3.f;
        d->lim.tick (l, r);
        oL[i] += l; oR[i] += r;
    }
}
} // namespace mosaic
