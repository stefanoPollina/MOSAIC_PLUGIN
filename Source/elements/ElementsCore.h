#pragma once
/* RESONANT ELEMENTS: the page's engine (formula-lab/elements/elements-dsp.js, RECore) in C++, line for line, on the same
   instrument tables (ElementsTables.h, generated from the page). Same arithmetic in the same order in doubles, the same 32-bit
   noise generator, the same float output buffers: renders match the page to rounding (tests/elements). */
#include <array>
#include <cstdint>
#include <string>
#include "ElementsTables.h"

namespace mosaic::elements
{
enum ExciteMode { Strike = 0, Flam, Roll, Rub, Scrape, Breathe };
// mallet: 0 auto (the instrument's own), 1 felt, 2 rubber, 3 wood, 4 hand, 5 finger
struct Params
{
    int inst = 0, excite = Strike, mallet = 0; double force = 0.45, rate = 0.5; int octave = 0;
    double size = 0.5, material = 0.7, decay = 0.6, position = 0.5, damp = 0, beat = 0.5, water = 0, level = 0.8; int voices = 6;
    // expressive play. hold: -2 auto (the instrument's own), -1 none, else the ExciteMode a held strike turns into. repeat: a quick re-strike rolls
    int hold = -2; bool repeat = true;
    double cutoff = 1, reso = 0;
    double holdT = 0.5, repeatT = 0.2, pressDepth = 1, bendDepth = 1;   // HOLD TIME, ROLL WINDOW, PRESSURE and BEND DEPTH   // TONE: a resonant low-pass after the voices (cutoff 0..1 = 40 Hz .. 20 kHz)
};
int holdAuto (int inst);   // the held gesture AUTO picks for an instrument (-1: none)
int instrumentIndex (const std::string& id);   // -1 if unknown

class Core
{
public:
    static constexpr int MAXM = 64, MAXG = 16, NV = 10;
    Core (double sampleRate, uint32_t seed);
    void setParams (const Params& p);   // the knobs that act on sounding notes re-tune them (at the next render)
    const Params& params() const { return P; }
    void noteOn (uint64_t id, int note, double vel);
    void noteOff (uint64_t id);
    void sustain (bool on);
    void panic();
    void setPressure (double press);   // 0..1, mod wheel / aftertouch: x1 .. x2.5 on the ongoing gestures
    void setBend (double bend);        // -1..1: POSITION +-0.5
    void choke();                      // a hand on it: everything sounding fades out over about 40 ms
    int activeVoices() const;
    void render (float* L, float* R, int off, int n);   // writes frames [off, off + n)

private:
    struct Voice
    {
        std::array<double, MAXM> re {}, im {}, c {}, s {}, R {}, w {}, gi {}, gn {}, gb {}, pl {}, pr {}; std::array<int, MAXM> grp {}, mk {}, md {};
        std::array<double, MAXG> gimp {}, glp {}, ga {}, gx {};
        int n = 0, ng = 0; bool active = false; double fade = 0, gainNow = 1;
        long long onT = 0; int holdLeft = 0, holdG = -1;
        uint64_t id = 0; int note = 0; long long age = 0; bool held = false, sustained = false; int inst = 0, excite = 0;
        uint32_t vrng = 0; double amp = 0, force0 = 0.5; long long ver = -1;
        double liveF = 1, scrRate = 0, ssc = 1, sss = 0; int rollIv = 1; bool wMoved = false;
        int pulseN = 0, pulseI = 0, pulse2 = -1; double pulseAmp = 0, pc = 1, ps = 0, pxr = 1, pxi = 0, pulse2Amp = 0, strikeNoise = 0;
        bool roll = false; int rollT = 0, rollAlt = 0; double rollEnv = 1;
        bool noiseOn = false; double nTarget = 0, nAtk = 0, nRel = 0, nlpA = 0, nGain = 0, rotDepth = 0, rc = 1, rs = 0, air = 0, scrAmp = 0;
        double nlp = 0, nenv = 0, phc = 1, phs = 0, lfc = 1, lfs = 0, hlp1 = 0, hlp2 = 0, slp = 0;
        double wc1 = 1, ws1 = 0, wc2 = 1, ws2 = 0, slosh = 0, sloshDec = 0, scc = 1, scs = 0; int wCount = 0;
        double b1 = 0, b2 = 0, bd1 = 0, bd2 = 0, bAmp = 0;
        double gl = 0, glAmt = 0, glDec = 0; int glN = 0;
        double slap = 0, slap0 = 0, slapDec = 0, slapA = 0, slapB = 0, slq = 0;
        bool part = false, pAll = false, pFirst = false; double pRate = 0, pBody = 0, pAmp = 0, hiss = 0, hA1 = 0, hA2 = 0, hOpen = 0, flutter = 0, rumble = 0, cluster = 0;
        int pMode = 0, clN = 0, clT = 0;   // pMode: 0 strike, 1 rub, 2 breathe, 3 roll
        double g1 = 0, g2 = 0, gd1 = 0, gd2 = 0, gNorm = 0, lc = 1, ls = 0;
    };
    double sr; uint32_t rng; Params P; std::array<Voice, NV> voices; long long ageCount = 0, ver = 0; bool sustainOn = false;
    double w1c, w1s, w2c, w2s;
    long long t = 0; double pm = 1, press = 0, bendPos = 0;
    double fc = 1, f1L = 0, f2L = 0, f1R = 0, f2R = 0; bool fOn = false;   // the sample clock; pressure's multiplier; bend's POSITION offset
    Voice* alloc();
    double noteHz (const Instrument& I, int note) const;
    void tune (Voice& v);
    void release (Voice& v);
    void excNoise (Voice& v, int ex);
    void beginGesture (Voice& v, int g);
    void renderVoice (Voice& v, float* L, float* R, int off, int n);
};
} // namespace mosaic::elements
