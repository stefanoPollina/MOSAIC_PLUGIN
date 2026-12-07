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
struct Params { int inst = 0; int excite = 0; double force = 0.45, size = 0.5, material = 0.7, decay = 0.6, level = 0.8; int voices = 6; };   // excite: 0 strike, 1 rub, 2 breathe
int instrumentIndex (const std::string& id);   // -1 if unknown

class Core
{
public:
    static constexpr int MAXM = 64, MAXG = 16, NV = 10;
    Core (double sampleRate, uint32_t seed);
    void setParams (const Params& p) { P = p; }
    const Params& params() const { return P; }
    void noteOn (uint64_t id, int note, double vel);
    void noteOff (uint64_t id);
    void sustain (bool on);
    void panic();
    int activeVoices() const;
    void render (float* L, float* R, int off, int n);   // writes frames [off, off + n)

private:
    struct Voice
    {
        std::array<double, MAXM> re {}, im {}, c {}, s {}, R {}, w {}, gi {}, gn {}, gb {}, pl {}, pr {}; std::array<int, MAXM> grp {};
        std::array<double, MAXG> gimp {}, glp {}, ga {}, gx {};
        int n = 0, ng = 0; bool active = false; double fade = 0, gainNow = 1;
        uint64_t id = 0; int note = 0; long long age = 0; bool held = false, sustained = false; int inst = 0, excite = 0;
        uint32_t vrng = 0; double amp = 0;
        int pulseN = 0, pulseI = 0, pulse2 = -1; double pulseAmp = 0, pc = 1, ps = 0, pxr = 1, pxi = 0, pulse2Amp = 0, strikeNoise = 0;
        bool noiseOn = false; double nTarget = 0, nAtk = 0, nRel = 0, nlpA = 0, nGain = 0, rotDepth = 0, rc = 1, rs = 0, air = 0;
        double nlp = 0, nenv = 0, phc = 1, phs = 0, lfc = 1, lfs = 0, hlp1 = 0, hlp2 = 0, slp = 0;
        double b1 = 0, b2 = 0, bd1 = 0, bd2 = 0, bAmp = 0;
        double gl = 0, glDec = 0; int glN = 0, glCount = 0;
        double slap = 0, slapDec = 0, slapA = 0;
        bool part = false, pAll = false, pFirst = false; double pRate = 0, pBody = 0, pAmp = 0, hiss = 0, hA1 = 0, hA2 = 0, flutter = 0; int pMode = 0;
        double g1 = 0, g2 = 0, gd1 = 0, gd2 = 0, gNorm = 0, lc = 1, ls = 0;
    };
    double sr; uint32_t rng; Params P; std::array<Voice, NV> voices; long long ageCount = 0; bool sustainOn = false;
    double nextRand();
    Voice* alloc();
    void release (Voice& v) { v.held = false; v.sustained = false; v.nTarget = 0; }
    void renderVoice (Voice& v, float* L, float* R, int off, int n);
};
} // namespace mosaic::elements
