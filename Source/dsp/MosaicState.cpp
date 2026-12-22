#include "MosaicState.h"
#include <cmath>
#include <map>

namespace mosaic
{
namespace
{
double num (const json::Value& v) { return v.type == json::Value::Number ? v.num : v.type == json::Value::Bool ? (v.b ? 1.0 : 0.0) : NaN; }
LfoWave lfoWave (const json::Value& v)
{
    if (v.type != json::Value::String || v.str.empty()) return LfoWave::missing;
    const auto& s = v.str;
    return s == "sine" ? LfoWave::sine : s == "square" ? LfoWave::square : s == "saw" ? LfoWave::saw : s == "sample" ? LfoWave::sample : s == "triangle" ? LfoWave::triangle : LfoWave::other;
}
OscWave oscWave (const json::Value& v)
{
    if (v.type != json::Value::String || v.str.empty()) return OscWave::missing;
    const auto& s = v.str;
    return s == "sine" ? OscWave::sine : s == "saw" ? OscWave::saw : s == "square" ? OscWave::square : s == "noise" ? OscWave::noise : s == "pink" ? OscWave::pink : OscWave::other;
}
double beatsOf (const json::Value& v)
{
    static const std::map<std::string, double> B { { "4/1", 16 }, { "2/1", 8 }, { "1/1", 4 }, { "1/2", 2 }, { "1/4", 1 }, { "1/8", 0.5 }, { "1/8d", 0.75 }, { "1/8t", 1.0 / 3 }, { "1/16", 0.25 }, { "1/16t", 1.0 / 6 }, { "1/32", 0.125 } };
    if (v.type != json::Value::String) return 0.25;
    auto it = B.find (v.str); return it == B.end() ? 0.25 : it->second;
}
FiltType filtType (const json::Value& t)
{
    if (t.type != json::Value::String || t.str.empty()) return FiltType::missing;
    const auto& s = t.str;
    return s == "lowpass" ? FiltType::lowpass : s == "highpass" ? FiltType::highpass : s == "bandpass" ? FiltType::bandpass : s == "notch" ? FiltType::notch : s == "comb" ? FiltType::comb : s == "formant" ? FiltType::formant : s == "drip" ? FiltType::drip : FiltType::other;
}
int destOf (const json::Value& v)
{
    if (v.type != json::Value::String || v.str.empty()) return D_none;
    const auto& s = v.str;
    if (const int x = xDest (s)) return x;
    if (s == "pitch") return D_pitch; if (s == "cutoff") return D_cutoff; if (s == "res") return D_res; if (s == "pwm") return D_pwm;
    if (s == "fm") return D_fm; if (s == "pan") return D_pan; if (s == "osc1") return D_osc1; if (s == "osc2") return D_osc2; if (s == "osc3") return D_osc3;
    if (s == "gate") return D_gate; if (s == "drip") return D_drip; if (s == "off") return D_off;
    static const char* lanes[] = { "fxecho", "fxverb", "fxphase", "fxdub", "elForce", "elVowel", "elAir", "elGrowl", "elTongue", "elGlottis", "elTension", "elGate" };
    for (int i = 0; i < 12; ++i) if (s == lanes[i]) return D_lane0 + i;
    static const char* mx[] = { "wtscan", "enva", "envd", "envs", "envr", "fena", "fend", "fens", "fenr", "mac1", "mac2", "mac3", "mac4",
                                "elforce", "elpos", "eldamp", "elwater", "elcut", "elreso", "elmat", "elsize", "eldecay", "elbeat", "wtm1", "wtm2", "wtm3", "wtm4", "wtcut", "wtres", "wtlevel" };
    for (int i = 0; i < (int) (sizeof mx / sizeof mx[0]); ++i) if (s == mx[i]) return D_wtscan + i;
    return D_none;
}
void env (Env& e, const json::Value& v)
{
    e.a = num (v["a"]); e.d = num (v["d"]); e.s = num (v["s"]); e.r = num (v["r"]); e.delay = num (v["delay"]); e.hold = num (v["hold"]);
    e.curve = num (v["curve"]); e.fade = num (v["fade"]); e.velocity = num (v["velocity"]); e.depth = num (v["depth"]);
}
void routes (std::vector<Route>& out, const json::Value& v)
{
    for (size_t i = 0; i < v.size(); ++i)
    {
        const auto& r = v[i]; Route ro;
        ro.a = num (r["a"]); ro.d = destOf (r["d"]);
        const auto& d = r["d"];
        ro.valid = r.isObject() && r["a"].truthy() && d.type == json::Value::String && ! d.str.empty() && d.str != "off";
        const auto& t = r["t"]; ro.t = t.type == json::Value::String ? (t.str == "A" ? 1 : t.str == "B" ? 2 : t.str == "both" ? 3 : 0) : 0;
        out.push_back (ro);
    }
}
void lfo (Lfo& l, const json::Value& v)
{
    l.present = v.isObject(); if (! l.present) return;
    l.wave = lfoWave (v["wave"]); l.rate = num (v["rate"]); l.morph = num (v["morph"]); l.fold = num (v["fold"]); l.retrig = v["retrig"].truthy();
    l.hasOsc = v["osc"].isArray(); routes (l.osc, v["osc"]);
    l.hasRoutes = v["routes"].isArray(); routes (l.routes, v["routes"]);
    const auto& q = v["seq"]; l.hasSeq = q.truthy();
    if (l.hasSeq)
    {
        l.seq.on = q["on"].truthy(); l.seq.length = num (q["length"]); l.seq.slew = num (q["slew"]); l.seq.beats = beatsOf (q["div"]); l.seq.bi = q["bi"].truthy();
        l.seq.fs = q["fs"].truthy(); l.seq.ea = num (q["ea"]); l.seq.ed = num (q["ed"]);
        const auto& st = q["steps"];
        for (size_t i = 0; i < st.size(); ++i)
        {
            const auto& s = st[i]; SeqStep k;
            k.t = s["t"].truthy(); k.p = num (s["p"]); k.s = num (s["s"]); k.v = num (s["v"]); k.r = num (s["r"]); k.mo = num (s["mo"]);
            const auto& ly = s["l"]; k.l = ly.type == json::Value::String && ! ly.str.empty() ? (ly.str == "AB" ? StepLayer::AB : ly.str == "A" ? StepLayer::A : StepLayer::B) : StepLayer::any;
            const auto& m = s["m"]; const std::string ms = m.type == json::Value::String && ! m.str.empty() ? m.str : "wave";
            k.m = ms == "wave" ? StepMode::wave : ms == "mul" ? StepMode::mul : ms == "step" ? StepMode::step : ms == "rand" ? StepMode::rand : ms == "off" ? StepMode::off : ms == "env" ? StepMode::env : StepMode::other;
            k.f = filtType (s["f"]);
            { const auto& P = s["pl"]; if (P.isObject()) { k.hasPl = true; for (const auto& kv : P.obj) { const int id = filterFieldId (kv.first); if (id && kv.second.type == json::Value::Number && std::isfinite (kv.second.num)) k.pl.emplace_back (id, kv.second.num); } } }
            k.w = lfoWave (s["w"]);
            l.seq.steps.push_back (k);
        }
    }
}
void layer (Layer& L, const json::Value& v)
{
    L.present = v.isObject(); if (! L.present) return;
    L.disabled = v["enabled"].type == json::Value::Bool && ! v["enabled"].b;
    env (L.amp, v["amp"]); env (L.filt, v["filt"]);
    const auto& f = v["filter"]; auto& F = L.filter;
    F.type = filtType (f["type"]);
    F.deess = num (f["deess"]); F.deessF = num (f["deessF"]); F.dsat = num (f["dsat"]);
    F.stype = filtType (f["stype"]); F.scut = num (f["scut"]); F.sres = num (f["sres"]);
    F.cutoff = num (f["cutoff"]); F.res = num (f["res"]); F.env = num (f["env"]); F.lfo = num (f["lfo"]); F.key = num (f["key"]); F.drive = num (f["drive"]);
    F.slope = num (f["slope"]); F.comb = num (f["comb"]); F.vowel = num (f["vowel"]);
    F.ping = num (f["ping"]); F.sweep = num (f["sweep"]); F.fall = num (f["fall"]); F.bubble = num (f["bubble"]); F.fm = num (f["fm"]);
    F.chirp = num (f["chirp"]); F.dwidth = num (f["dwidth"]); F.density = num (f["density"]); F.dsize = num (f["dsize"]); F.dguard = num (f["dguard"]);
    {
        const auto& m = f["dripMode"]; const std::string s = m.type == json::Value::String ? m.str : "";
        F.dripStyleSplash = s == "splash"; F.dripStyleStream = s == "stream"; F.dripStorm = s == "storm"; F.drip3d = s == "3d";
        F.dripMode = (s == "even") ? DripMode::even : (s == "rain" || F.dripStyleSplash || F.dripStyleStream) ? DripMode::rain : DripMode::both;
    }
    for (int i = 0; i < 3; ++i)
    {
        const auto& o = v["osc"][(size_t) i]; auto& O = L.osc[(size_t) i];
        O.wave = oscWave (o["wave"]); O.octave = num (o["octave"]); O.semi = num (o["semi"]); O.fine = num (o["fine"]); O.level = num (o["level"]);
        O.pwm = num (o["pwm"]); O.fold = num (o["fold"]); O.ring = num (o["ring"]); O.sync = num (o["sync"]); O.xmod = num (o["xmod"]); O.sub = num (o["sub"]);
    }
    L.character = num (v["character"]); L.fmRatio = num (v["fmRatio"]); L.fmIndex = num (v["fmIndex"]); L.pdDepth = num (v["pdDepth"]); L.level = num (v["level"]);
    { const std::string m = v["fmMode"].strOr ("off"); L.fmMode = m == "fm" ? FmMode::fm : m == "pd" ? FmMode::pd : m == "both" ? FmMode::both : FmMode::off; }
    { const std::string c = v["pdCurve"].strOr ("bend"); L.pdCurve = c == "sine" ? PdCurve::sine : c == "pulse" ? PdCurve::pulse : c == "res1" ? PdCurve::res1 : c == "res2" ? PdCurve::res2 : c == "res3" ? PdCurve::res3 : PdCurve::bend; }
}
} // namespace

int xDest (const std::string& n)
{
    static const std::map<std::string, int> X { { "fold1", 1 }, { "fold2", 2 }, { "fold3", 3 }, { "xmod1", 4 }, { "sync2", 5 }, { "sync3", 6 }, { "ring2", 7 }, { "ring3", 8 },
        { "sub1", 9 }, { "sub2", 10 }, { "sub3", 11 }, { "pd", 12 }, { "drive", 13 }, { "vowel", 14 }, { "pitch1", 15 }, { "pitch2", 16 }, { "pitch3", 17 }, { "pwm1", 18 },
        { "pwm2", 19 }, { "pwm3", 20 }, { "ping", 21 }, { "sweep", 22 }, { "fall", 23 }, { "bubble", 24 }, { "dwob", 25 }, { "comb", 26 }, { "xmod2", 27 }, { "xmod3", 28 },
        { "ring1", 29 }, { "sync1", 30 }, { "fmratio", 31 }, { "slope", 32 }, { "fenv", 33 }, { "fkey", 34 }, { "chirp", 35 }, { "dwidth", 36 }, { "density", 37 },
        { "dsize", 38 }, { "dguard", 39 }, { "deess", 100 }, { "deessf", 101 }, { "dsat", 102 } };   // trial 76: the DRIP DE-ESS / SAT routes (the page's 40-42; 40-51 and 60-89 are taken here)
    auto it = X.find (n); return it == X.end() ? 0 : it->second;
}

static const char* FILTER_FIELDS[] = { nullptr, "cutoff", "res", "env", "lfo", "key", "drive", "slope", "comb", "vowel", "ping", "sweep", "fall", "bubble", "fm",
    "chirp", "dwidth", "density", "dsize", "dguard", "deess", "deessF", "dsat", "scut", "sres" };
int filterFieldId (const std::string& k)
{
    for (int i = 1; i < (int) (sizeof FILTER_FIELDS / sizeof FILTER_FIELDS[0]); ++i) if (k == FILTER_FIELDS[i]) return i;
    return 0;
}
void setFilterField (Filter& f, int id, double v)
{
    double* p[] = { nullptr, &f.cutoff, &f.res, &f.env, &f.lfo, &f.key, &f.drive, &f.slope, &f.comb, &f.vowel, &f.ping, &f.sweep, &f.fall, &f.bubble, &f.fm,
                    &f.chirp, &f.dwidth, &f.density, &f.dsize, &f.dguard, &f.deess, &f.deessF, &f.dsat, &f.scut, &f.sres };
    if (id > 0 && id < (int) (sizeof p / sizeof p[0])) *p[id] = v;
}

static CtConf ctFromJson (const json::Value& X)
{
    CtConf C; if (! X.isObject()) return C; C.present = true;
    auto key = [] (const json::Value& x) { const auto k = x.type == json::Value::String ? x.str : std::string(); return k == "m" ? 0 : k == "w" ? 1 : k == "f" ? 2 : k == "e" ? 3 : -1; };
    auto mode = [] (const json::Value& x) { const auto m = x.strOr (""); return m == "smooth" ? 1 : m == "stepped" ? 2 : 0; };
    auto arr = [] (const json::Value& a, std::vector<double>& out, size_t lo, size_t hi) {
        if (! a.isArray() || a.size() < lo || a.size() > hi) return; std::vector<double> t;
        for (size_t i = 0; i < a.size(); ++i) { if (a[i].type != json::Value::Number || ! std::isfinite (a[i].num)) return; t.push_back (a[i].num); }
        out = t; };
    for (size_t k = 0; k < 2; ++k)
    {
        const auto& q = X["s"][k]; auto& o = C.s[k]; if (! q.isObject()) continue;
        o.on = q["on"].type == json::Value::Bool ? q["on"].b : q["on"].truthy();   // !!q.on
        const auto by = q["by"].strOr ("sound"); o.by = by == "pattern" ? 1 : by == "steps" ? 2 : by == "sound" ? 0 : 3;   // 3: unknown (acts as sound)
        o.src = q.has ("src") ? key (q["src"]) : 3;
        o.tgt = q.has ("tgt") ? key (q["tgt"]) : 0;
        o.lane = q.has ("lane") ? (int) q["lane"].numOr (0) : 4;
        o.stepLane = q["stepSrc"].strOr ("seq") == "lane";
        o.amt = q["amt"].orNum (0); o.att = q["att"].orNum (5); o.rel = q["rel"].orNum (180); o.thr = q["thr"].orNum (-30);
        o.heard = ! (q["heard"].type == json::Value::Bool && ! q["heard"].b);
        arr (q["curve"], o.curve, 2, 65); o.curveMode = mode (q["curveMode"]);
        arr (q["stepShape"], o.stepShape, 2, 65); o.stepMode = q.has ("stepMode") ? mode (q["stepMode"]) : 1;
        o.slen = q["slen"].orNum (1); o.depthSet = q["depthMode"].strOr ("follow") == "set";
        arr (q["depths"], o.depths, 16, 16);
    }
    const auto& D = X["dyn"]; auto& d = C.dyn;
    if (D.isObject())
    {
        d.on = D["on"].truthy();
        const auto m = D["mode"].strOr ("duck"); d.mode = m == "gate" ? 1 : m == "swell" ? 2 : 0;
        const auto& f = D["follow"]; const std::string fs = f.type == json::Value::Number ? std::to_string ((int) f.num) : f.strOr ("1");
        d.follow = fs == "b" ? 3 : fs == "1" ? 1 : fs == "2" ? 2 : 0;
        d.range = D["range"].orNum (-18); d.att = D["att"].orNum (2); d.hold = D["hold"].orNum (0); if (! D.has ("hold")) d.hold = 40;
        d.rel = D["rel"].orNum (220); d.look = D["look"].orNum (0); d.knee = D["knee"].orNum (6);
        const auto sy = D["sync"].strOr ("1/8"); d.sync = sy == "1/16" ? 0.25 : sy == "1/4" ? 1 : sy == "1/2" ? 2 : sy == "1/1" ? 4 : 0.5;
        d.mix = D["mix"].numOr (1); if (D["mix"].type == json::Value::Null) d.mix = 1;
        arr (D["shape"], d.shape, 2, 65); d.shapeMode = D.has ("shapeMode") ? mode (D["shapeMode"]) : 1;
    }
    return C;
}

State stateFromJson (const json::Value& v)
{
    State S; S.present = v.isObject(); if (! S.present) return S;
    S.glideAll = num (v["glideAll"]);
    S.ct = ctFromJson (v["crosstalk"]);
    S.bendRange = num (v["bendRange"]); S.detune = num (v["detune"]); S.unison = num (v["unison"]); S.bpm = num (v["bpm"]); S.duck = num (v["duck"]); S.duckRel = num (v["duckRel"]); S.duckShape = num (v["duckShape"]); S.duckRate = num (v["duckRate"]);
    { const auto& K = v["comb"]; if (K.isObject()) { S.combOn = true; S.combTune = K["tune"].numOr (0.35); S.combFb = K["fb"].numOr (0.55); S.combMix = K["mix"].numOr (0.35); } }
    { const auto& E = v["envf"]; if (E.isObject()) { S.envOn = true; S.envSens = E["sens"].numOr (0.65); S.envRes = E["res"].numOr (0.48); S.envRange = E["range"].numOr (0.55); } }
    { const auto& G = v["fg"]; if (G["steps"].size() > 0) { S.fgOn = true; for (size_t i = 0; i < 16; ++i) S.fgSteps[i] = i < G["steps"].size() && G["steps"][i].numOr (0) != 0 ? 1 : 0;
        S.fgCut = G["cut"].numOr (0.42); S.fgRes = G["res"].numOr (0.35); S.fgDepth = G["depth"].numOr (0.85); } }
    S.hasLfo = v["lfo"].isArray(); for (size_t i = 0; i < 8; ++i) lfo (S.lfo[i], v["lfo"][i]);
    S.hasLfoB = v["lfoB"].truthy() && v["lfoB"].isArray(); if (S.hasLfoB) for (size_t i = 0; i < 8; ++i) lfo (S.lfoB[i], v["lfoB"][i]);
    S.hasMod = v["mod"].isArray();
    for (size_t i = 0; i < v["mod"].size(); ++i)
    {
        const auto& m = v["mod"][i]; ModSlot s; s.present = m.isObject();
        s.amount = num (m["amount"]); s.dest = destOf (m["dest"]);
        const auto& src = m["src"];
        if (src.type == json::Value::String)
        {
            const auto& n = src.str;
            s.src.code = n == "lfo1" ? 1 : n == "lfo2" ? 2 : n == "amp" ? 3 : n == "filter" ? 4 : n == "vel" ? 5 : n == "wheel" ? 6 : n == "key" ? 7 : n == "drip" ? 8 : n == "rain" ? 9 : n == "wtscan" ? 20 : n == "wtmotion" ? 21 : n == "ellevel" ? 22 : 0;
            s.src.lfoN = (n.size() == 4 && n[0] == 'l') ? (int) (unsigned char) n[3] - 49 : -1000;
        }
        else s.src.lfoN = -1000;
        const auto& t = m["target"]; s.target = t.type == json::Value::String ? (t.str == "A" ? 1 : t.str == "B" ? 2 : t.str == "both" ? 3 : 0) : 0;
        S.mod.push_back (s);
    }
    const auto& L = v["layers"]; S.hasLayers = L.truthy();
    if (S.hasLayers) { layer (S.A, L["A"]); layer (S.B, L["B"]); }
    const auto& U = v["lfoSeq"];
    S.lfoSeq.present = U.isObject();
    if (S.lfoSeq.present)
    {
        S.lfoSeq.on = U["on"].truthy(); S.lfoSeq.retrig = U["retrig"].truthy(); S.lfoSeq.hasGrid = U["grid"].truthy();
        for (size_t i = 0; i < U["grid"].size(); ++i) S.lfoSeq.grid.push_back ((int) (long long) U["grid"][i].numOr (0));
        S.lfoSeq.beats = beatsOf (U["div"]); S.lfoSeq.steps = num (U["steps"]); S.lfoSeq.xfade = num (U["xfade"]);
    }
    return S;
}
} // namespace mosaic
