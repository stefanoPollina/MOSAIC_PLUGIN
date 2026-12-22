#pragma once
/* Continuum Mosaic's sound state, as the voice engine reads it (the page's slimState()).
   Numbers are kept raw (NaN = missing/null) so each read can apply the prototype's own default the same way
   (`x || d` and `x == null ? d : x` differ); strings become small enums. Built off the audio thread. */
#include <array>
#include <cmath>
#include <limits>
#include <string>
#include <vector>
#include "MiniJson.h"

namespace mosaic
{
constexpr double NaN = std::numeric_limits<double>::quiet_NaN();
inline double OR (double x, double d) { return (x != x || x == 0) ? d : x; }   // JS: x || d
inline double NUL (double x, double d) { return x != x ? d : x; }               // JS: x == null ? d : x

enum class LfoWave : int { missing = -1, sine, square, saw, sample, triangle, other };
enum class OscWave : int { missing = -1, sine, saw, square, noise, pink, other };
enum class FiltType : int { missing = -1, lowpass, highpass, bandpass, notch, comb, formant, drip, other };
enum class DripMode : int { both, even, rain, splash, stream, storm, threeD };
enum class FmMode : int { off, fm, pd, both };
enum class PdCurve : int { bend, sine, pulse, res1, res2, res3 };
enum class StepMode : int { wave, mul, step, rand, off, env, other };   // env: trial 77's envelope step; other: an unknown mode (behaves like rand, not step-like)
enum class StepLayer : int { any, A, B, AB };

// mod sources: 0 = none; 1 lfo1, 2 lfo2, 3 amp, 4 filter, 5 vel, 6 wheel, 7 key, 8 drip, 9 rain; 10+n = "l??N" (n = char3 - '1', 0..7)
struct ModSrc { int code = 0; int lfoN = -1; };   // lfoN: the 4-char "l..N" index the prototype reads (charCode(3) - 49), or -1
// destinations: 1..39 = the cross-destinations (X_DEST); then these
enum Dest : int { D_none = 0, D_pitch = 40, D_cutoff, D_res, D_pwm, D_fm, D_pan, D_osc1, D_osc2, D_osc3, D_gate, D_drip, D_off };
// the cross-engine destinations (trials 55-56): summed per voice; the plugin passes the newest voice's sums to TABLE, Elements and the page
//   D_wtscan: TABLE's scan · D_env0+0..7: amp then filter A D S R (per voice, live) · D_mac0+0..3: the performance macros
//   D_xi0+0..9: Elements FORCE POSITION DAMP WATER CUTOFF RESO MATERIAL SIZE DECAY BEAT · D_xi0+10..16: TABLE M1-M4, CUTOFF, RES, LEVEL
enum MxDest : int { D_wtscan = 60, D_env0 = 61, D_mac0 = 69, D_xi0 = 73, D_mxEnd = 90 };
// trial 80: lanes to the FX bus (FX · Echo, Reverb, Phaser, Dub throw); trial 87: lanes to Resonant Elements (ELEM · Force .. Gate)
enum LaneDest : int { D_lane0 = 110, D_laneFx = 110, D_laneEl = 114, D_laneElGate = 121, D_laneEnd = 122 };
constexpr int XI_N = 17, XI_EL = 10;
// sources beside them: 20 = TABLE scan, 21 = TABLE MOTION, 22 = Elements' level

struct Env { double a = NaN, d = NaN, s = NaN, r = NaN, delay = NaN, hold = NaN, curve = NaN, fade = NaN, velocity = NaN, depth = NaN; };
struct Osc { OscWave wave = OscWave::missing; double octave = NaN, semi = NaN, fine = NaN, level = NaN, pwm = NaN, fold = NaN, ring = NaN, sync = NaN, xmod = NaN, sub = NaN; };
struct Filter
{
    FiltType type = FiltType::missing; double cutoff = NaN, res = NaN, env = NaN, lfo = NaN, key = NaN, drive = NaN, slope = NaN, comb = NaN, vowel = NaN;
    double ping = NaN, sweep = NaN, fall = NaN, bubble = NaN, fm = NaN, chirp = NaN, dwidth = NaN, density = NaN, dsize = NaN, dguard = NaN;
    double deess = NaN, deessF = NaN, dsat = NaN;          // trial 75: DRIP DE-ESS and SAT
    FiltType stype = FiltType::missing; double scut = NaN, sres = NaN;   // trial 79: the second filter in series
    DripMode dripMode = DripMode::both; bool dripStorm = false, drip3d = false, dripStyleSplash = false, dripStyleStream = false;
};
struct Layer
{
    bool present = false, disabled = false;
    Env amp, filt; Filter filter; std::array<Osc, 3> osc {};
    double character = NaN, fmRatio = NaN, fmIndex = NaN, pdDepth = NaN, level = NaN;
    FmMode fmMode = FmMode::off; PdCurve pdCurve = PdCurve::bend;
};
struct Route { double a = 0; int d = D_none; int t = 0; bool valid = false; };   // t: 0 own, 1 A, 2 B, 3 both
struct SeqStep { bool t = false; double p = NaN, s = NaN, v = NaN, r = NaN, mo = NaN; StepLayer l = StepLayer::any; StepMode m = StepMode::wave; LfoWave w = LfoWave::missing;
    FiltType f = FiltType::missing;                         // trial 77: the filter type this step switches to (seq.fs)
    bool hasPl = false; std::vector<std::pair<int, double>> pl; };   // trial 78: parameter locks (filter field id, value)
struct LfoSeq { bool on = false; double length = NaN, slew = NaN; double beats = 0.25; bool bi = false; std::vector<SeqStep> steps; bool fs = false; double ea = NaN, ed = NaN; };
struct Lfo
{
    bool present = false; LfoWave wave = LfoWave::missing; double rate = NaN, morph = NaN, fold = NaN; bool retrig = false;
    std::vector<Route> osc, routes; bool hasOsc = false, hasRoutes = false; LfoSeq seq; bool hasSeq = false;
};
struct ModSlot { bool present = false; double amount = NaN; ModSrc src; int dest = D_none; int target = 0; };   // target: 0 skip, 1 A, 2 B, 3 both
struct USeq { bool present = false, on = false, retrig = false; std::vector<int> grid; bool hasGrid = false; double beats = 0.25, steps = NaN, xfade = NaN; };

// CROSSTALK (trials 106, 109): two slots (one engine's sound, an LFO lane's pattern, or exact steps shape another engine's level) and DYNAMICS.
// Engines: 0 m (Mosaic), 1 w (wave), 2 f (formula), 3 e (Resonant), -1 none. As the page's sane(): defaults for everything missing.
struct CtSlot
{
    bool on = false; int by = 0; int src = 3, lane = 4, tgt = 0; bool stepLane = false;   // by: 0 sound, 1 pattern, 2 steps; stepLane: steps from an LFO lane (else the SEQ)
    double amt = 0, att = 5, rel = 180, thr = -30; bool heard = true;
    std::vector<double> curve { 0, 0.25, 0.5, 0.75, 1 }; int curveMode = 0;   // modes: 0 straight, 1 smooth, 2 stepped
    std::vector<double> stepShape { 1, 0.96, 0.88, 0.76, 0.62, 0.49, 0.37, 0.27, 0.19, 0.13, 0.08, 0.05, 0.03, 0.02, 0.01, 0, 0 }; int stepMode = 1;
    double slen = 1; bool depthSet = false; std::vector<double> depths = std::vector<double> (16, 1.0);
};
struct CtDyn
{
    bool on = false; int mode = 0; int follow = 1;   // mode: 0 duck, 1 gate, 2 swell; follow: 1, 2 or 3 (both)
    double range = -18, att = 2, hold = 40, rel = 220, look = 0, knee = 6, sync = 0.5, mix = 1;   // sync in beats
    std::vector<double> shape { 0, 0.06, 0.22, 0.42, 0.62, 0.8, 0.92, 0.98, 1 }; int shapeMode = 1;
};
struct CtConf { bool present = false; std::array<CtSlot, 2> s {}; CtDyn dyn {}; };

struct State
{
    CtConf ct;   // state.crosstalk
    bool present = false;
    double glideAll = NaN;   // trial 75: GLIDE for every step lane
    double bendRange = NaN, detune = NaN, unison = NaN, bpm = NaN, duck = NaN, duckRel = NaN, duckShape = NaN, duckRate = NaN;
    bool combOn = false; double combTune = 0.35, combFb = 0.55, combMix = 0.35;   // RESO COMB (state.comb)
    bool envOn = false; double envSens = 0.65, envRes = 0.48, envRange = 0.55;   // ENVELOPE FILTER (state.envf)
    bool fgOn = false; int fgSteps[16] {}; double fgCut = 0.42, fgRes = 0.35, fgDepth = 0.85;   // PSY FILTER GATE (state.fg)   // duck: the 1/4-note sidechain pump (fx.duckDepth)
    std::array<Lfo, 8> lfo {}; bool hasLfo = false;
    std::array<Lfo, 8> lfoB {}; bool hasLfoB = false;
    std::vector<ModSlot> mod; bool hasMod = false;
    Layer A, B; bool hasLayers = false;
    USeq lfoSeq;
};

State stateFromJson (const json::Value& v);
int filterFieldId (const std::string& k);          // parameter locks: a filter field's id (0 = not a number field)
void setFilterField (Filter& f, int id, double v);
int xDest (const std::string& name);   // X_DEST, 0 when not one
} // namespace mosaic
