#pragma once
/* RESONANT ELEMENTS: the page's engine (formula-lab/elements/elements-dsp.js, RECore) in C++, line for line, on the same
   instrument tables (ElementsTables.h, generated from the page). Same arithmetic in the same order in doubles, the same 32-bit
   noise generator, the same float output buffers: renders match the page to rounding (tests/elements). */
#include <array>
#include <cstdint>
#include <string>
#include <vector>
#include "ElementsTables.h"

namespace mosaic::elements
{
enum ExciteMode { Strike = 0, Flam, Roll, Rub, Scrape, Breathe, Blow, Swell, Sigh, Pulse, Cascade };   // Blow .. Cascade: the breath cores (trial 57)
// mallet: 0 auto (the instrument's own), 1 felt, 2 rubber, 3 wood, 4 hand, 5 finger
struct Params
{
    int inst = 0, excite = Strike, mallet = 0; double force = 0.45, rate = 0.5; int octave = 0;
    double size = 0.5, material = 0.7, decay = 0.6, position = 0.5, damp = 0, beat = 0.5, water = 0, level = 0.8; int voices = 6;
    // expressive play. hold: -2 auto (the instrument's own), -1 none, else the ExciteMode a held strike turns into. repeat: a quick re-strike rolls
    int hold = -2; bool repeat = true;
    double cutoff = 1, reso = 0;
    double holdT = 0.5, repeatT = 0.2, pressDepth = 1, bendDepth = 1;
    // BREATH & AIR: breath noise, register threshold, vibrato, didgeridoo mouth vowel and growl; SNAP to the minor pentatonic (tonic -1: the instrument's own)
    double air = 0.5, overblow = 0.5, vibrato = 0.2, vowel = 0.35, growl = 0; bool snap = false; int tonic = -1;
    // BREATH PHRASES (trial 59): up to 32 syllables at positions (beats) in a cycle; code = stroke + 10 x vowel + 90 x flags; bpm: the SEQ's tempo
    bool mouth = false; double human = 0.5, bpm = 120, mCycle = 4; int mN = 0;
    std::array<double, 32> mPos {}, mDur {}, mVel {}, mGl {}, mVox {}, mBend {}; std::array<int, 32> mCode {};
    // DRUMS & VOICING (trial 61). bright: trial 60's voicing exactly. CONDITIONS (skin drums): heat, wet (DAMP), hide (0 deer .. 1 buffalo),
    // fur, back (0 open, 1 brace, 2 lacing, 3 rattles). ENHANCE: low (0 off, 1 808, 2 kick, 3 sub, 4 bass) and lowAmt, skin, presence,
    // warmth, tail. DRONE FLUTES: drone1 / drone2 (0 off, 1 tonic, 2 octave under, 3 fifth), droneLvl. All neutral by default.
    bool bright = false; double heat = 0.5, wet = 0.5, hide = 0.4; bool fur = false; int back = 0;
    int low = 0; double lowAmt = 0.5, skin = 0.5, presence = 0.5, warmth = 0, tail = 0.5;
    int drone1 = 1, drone2 = 3; double droneLvl = 0.7;
    // RHYTHMS (trials 63, 64, 69; ElementsRhythm.cpp): the rhythm as the page read it (rPos beats, rMs, rVel, rZone -1 = POSITION, rKind 0 open
    // 1 muted 2 fingertip ghost), HUMAN, ACCEL, TIMER, the CALLBACK counter; GHOST fill; RUN WITH SEQ on NOTE, KICK ON CENTRE
    static constexpr int RY_MAX = 160;
    bool rhythm = false, rHas = false; double rHuman = 0.3, rAccel = 0, rTimer = 0, rCall = 0, rCycle = 1; int rN = 0;
    std::array<double, RY_MAX> rPos {}, rMs {}, rVel {}, rZone {}; std::array<int, RY_MAX> rKind {};
    double rGhost = 0, rGhLvl = 0.25, rGhFeel = 0; int rGhDiv = 4;
    // THE CHAMBER (trials 85, 86, 89): TRACT, TENSION, TONGUE, GLOTTIS, CHEEK, FLARE, GLUE, VOICE interval; LANES (trial 87): PULSE GATE MOUTH, FEEL, DUO;
    // THE MACROS (trial 88): PULSE, FEEL, CHAMBER, BREATH, VOICE, SPACE (centre = no change)
    bool tract = false; double tension = 0.5, tongue = 0.5, glottis = 0.5, cheek = 0.5, flare = 0, glue = 0; int vInt = 0;
    double pgMouth = 0, pgFeel = 0; bool duo = false;
    double mPulse = 0.5, mFeel = 0.5, mChamber = 0.5, mBreath = 0.5, mVoice = 0.5, mSpace = 0.5;
    bool rSeq = false, rLowC = false; int rNote = 40;   // HOLD TIME, ROLL WINDOW, PRESSURE and BEND DEPTH   // TONE: a resonant low-pass after the voices (cutoff 0..1 = 40 Hz .. 20 kHz)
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
    void noteOn (uint64_t id, int note, double vel);    // trials 63-69: RUN WITH SEQ -> ENHANCE bus -> RHYTHM -> the instrument
    void noteOff (uint64_t id);
    void sustain (bool on);
    void panic();
    static constexpr uint64_t RY_ID = 0xF00D000000000001ull, SEQ_ID = 0xF00D000000000002ull;   // the page's 'ry' and 'seq' voices
    void setPressure (double press);   // 0..1, mod wheel / aftertouch: x1 .. x2.5 on the ongoing gestures
    void setBend (double bend);        // -1..1: POSITION +-0.5
    void choke();                      // a hand on it: everything sounding fades out over about 40 ms
    void setPressureExpr (double press);   // the page's expr message: as setPressure, and a re-voiced skin drum re-tunes (trial 61)
    int activeVoices() const;
    void idle (int n);                 // silence: nothing renders, but the clock and the mouth's beat go on
    void mouthSync (double beat);      // the SEQ's beat at this sample (the rhythmic mouth locks to it)
    void render (float* L, float* R, int off, int n);   // writes frames [off, off + n)
    // LANES PLAY ELEMENTS (trial 87): the synth's 8 lane channels for this block (nullptr / fewer than 8: none), then the gate on the block's output
    void elIn (const float* const* li, int nch, int n);
    void elGate (float* L, float* R, int n, float* gch);   // gch: the gate lane (PULSE may scale it in place)
    int curLine = 0;   // DUO: the layer the next note comes from (0 A, 1 B)

private:
    // the engine before trial 63 (ElementsCore.cpp), and the layers the page wraps round it (ElementsRhythm.cpp)
    void noteOnB (uint64_t id, int note, double vel); void noteOffB (uint64_t id); void panicB(); int activeB() const; void renderB (float* L, float* R, int off, int n);
    void noteOnRy (uint64_t id, int note, double vel); void noteOffRy (uint64_t id); int activeRy() const; void renderRy (float* L, float* R, int off, int n);
    void noteOnEq (uint64_t id, int note, double vel); int activeEq() const; void renderEq (float* L, float* R, int off, int n);
    void ryCallback (bool stopAfter); double ryRate() const; void ryFill(); void ryFillRy(); void ryStrike (double vel, double zone, int kind);
    void ryStrikeGs (double vel, double zone, int kind); void ryStrikeRy (double vel, double zone, int kind); bool ryPlays() const;
    void setParamsRy (const Params& p, double call0);
    // RHYTHM state
    std::array<double, Params::RY_MAX> rPos {}, rMs {}, rVel {}, rZone {}; std::array<int, Params::RY_MAX> rKind {}; int rN = 0; double rCycle = 1; bool rAlloc = false;
    struct Held { uint64_t id; int note; double vel; }; std::vector<Held> ryHeld;
    struct Ev { double s, vel, zone; int kind; }; std::vector<Ev> ryQ;
    bool ryRun = false, ryStopAfter = false, ryHasNote = false; int ryCall = 0, ryNote = 0, ryCallK = 0; double ryKeyVel = 0, ryT0 = 0, ryBeat = 0, ryNextCyc = 0, ryDone = -1, ryCallT0 = 0, ryCallNext = 0;
    // ENHANCE bus (trial 64)
    struct LowT { double lowA = 0, lowF = 0, lowSw = 0, lowS = 1, lowSD = 0, lowD = 0, lowPh = -1, lowR = 1; int lowAt = 0, lowAtN = 0, lowC = 0; } eqT; bool eqHasT = false; double eqF = 0, eqPh = -1, eqE = 0, eqFs = 0; int eqBusy = 0, eqRing = 0;
    std::array<std::vector<double>, 4> eqD; std::array<int, 4> eqW {}; std::array<double, 4> eqLp {}; bool eqHasD = false; double eqPk = 0, eqF2 = 0, eqG = 1;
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
        // BREATH & AIR (ElementsBreath.cpp): the bore and jet delay lines (made once, in the constructor) and the breath core's state
        bool ba = false, started = false; std::vector<double> bb, jb; int wi = 0, tick = 0, reg = 1, kick = 0, rel = -1, cN = 0;
        long long gT = 0; double cCnt = 0;
        double B = 0, Bt = 0, lp = 0, D = 0, J = 0, Dt = 2, Jt = 2, nl = 0, chA = 0, y1 = 0, y2 = 0, pb = 0, rx = 0, dx = 0, dy = 0, fa1 = 0, fa2 = 0, fb1 = 0, fb2 = 0;
        double c1 = 0, c2 = 0, cPrev = 0, cLast = -1, cPer = 0, cf = 0, per0 = 100, vph = 0, gph = 0, pph = 0, vel = 0, tongue = 0, semi = 0, semiT = 0;
        double fs = 440, Ts = 100, bias = 0, growl = 0, vw = 0, bpe = 0, bpd = 0, a = 0, g = 0, ta1 = 0, ta2 = 0, ta3 = 0, an = 0, airG = 0, turb = 0;
        double lb1 = 0, lb2 = 0, gk = 0, gw = 0, hr = 0, fA1 = 0, fA2 = 0, fA3 = 0, fB1 = 0, fB2 = 0, fB3 = 0;
        // the phrase: the syllable sounding, its stroke, time, length, loudness, flags, toot register, glide, voice interval, bend; the voice, flutter, hum, formants
        int pI = -1, pK = 0, pFl = 0, pTr = 0; double pCyc = -1e9, pT = 0, pDur = 0, pG = 1, pV = 0.85, pGl = 0.02, pVr = 0, pBT = 0, pB = 0, Bm = 1;
        double vox = 0, fph = 0, hum = 0, hph = 0, hw = 0, f1c = 500, f2c = 1000, f1T = 500, f2T = 1000;
        // DRUMS & VOICING (trial 61, ElementsVoicing.cpp): the re-voiced slap, the stroke, the uneven hide's pairs, the open back and what is on
        // the back of the drum, the mallet resting on a ringing skin, LOW under the note
        bool bright = false; double slp2 = 0, slq2 = 0, slq3 = 0, vpo = 0; std::array<unsigned char, MAXM> dp {}; int np2 = 0;
        bool mb = false; int bk = 0, chk = 0; double chkG = 1, hpA = 0, h1l = 0, h2l = 0, h1r = 0, h2r = 0, bAmpRef = 0, ol = 0, orr = 0;
        double cbA = 0, cbB = 0, cbC = 0, cbD = 0, bc1 = 0, bs1 = 0, bc2 = 0, bs2 = 0;
        double le = 0, ln1 = 0, ln2 = 0, ln3 = 0, ln4 = 0, ln5 = 0, lA = 0, lR = 0, lH = 0, lL = 0;
        std::array<double, 6> rtX {}; std::array<double, 3> rtc {}, rts {}; double rtE = 0, rtV = 0, rtD = 0, rtP = 0, rtl1 = 0, rtl2 = 0, rtLA = 0;
        double lowA = 0, lowF = 0, lowSw = 0, lowS = 1, lowSD = 0, lowD = 0, lowPh = 0, lowR = 1; int lowAt = 0, lowAtN = 1, lowC = 0;
        // trial 83: the breath-rest clock and the lip tamer; trial 85: the mouth's tube (two buffers each way, swapped every sample); trial 87: DUO's line
        bool brHas = false; double brT = 0, tm1 = 0, tm2 = 0, tmEh = 0, tmEa = 0;
        std::array<std::array<double, 64>, 2> wgFw {}, wgBw {}; std::array<double, 64> wgR {}; std::array<double, 5> wgW {}; int wgPar = 0, wgN = 0; bool wgOn = false;
        double wgPm = 0, wgZm = 1, wgRg = 0.8, wgGl = 0, wgGc = 0.02, wgDl = 0, wgDc = 0.03, wgD2 = 0, wgD3 = 0, wgOut = 0;
        int elLn = 0;
    };
    double sr; uint32_t rng; Params P; std::array<Voice, NV> voices; long long ageCount = 0, ver = 0; bool sustainOn = false;
    double w1c, w1s, w2c, w2s;
    long long t = 0; double pm = 1, press = 0, bendPos = 0;
    double fc = 1, f1L = 0, f2L = 0, f1R = 0, f2R = 0; bool fOn = false;
    std::array<uint64_t, 16> baIds {}; std::array<int, 16> baNotes {}, baInst {}; int baN = 0;   // the breath keys held, newest last
    // DRUMS & VOICING (trial 61)
    struct Cond { double pit = 1, ring = 1, slope = 0, un = 0, low = 1, hi = 0, atk = 1, glide = 1; };
    Cond cv; double ckHeat = -1, ckWet = -1, ckHide = -1; int ckFur = -1, ckRv = -1;
    std::array<double, 8> wTab {}; double wKey = -1;
    std::array<std::array<double, 5>, 4> bqC {}; int bqN = 0; std::array<double, 16> bqS {}; bool bodyOn = false;
    int bqLow = -1; double bqLowAmt = -1, bqSkin = -1, bqPres = -1, bqWarm = -1;
    std::array<uint64_t, 16> dHeld {}; int dN = 0, dInst = -1;   // DRONE FLUTES: the melody keys held, and the flute the drones belong to
    const Cond& cond();
    double memW (int k, double pos);
    double memT (int k, double pos);
    int dronePipe (int inst, int k);
    void noteOn0 (uint64_t id, int note, double vel);   // noteOn / noteOff before the drone flutes' wrapper
    void noteOff0 (uint64_t id);
    void memOn (Voice& v, const Instrument& I, int note, double v01, bool fresh, bool struck);
    void memBack (Voice& v, double l, double r, double nz);
    void lowOn (Voice& v, const Instrument& I, int note, double v01, bool struck);
    double lowTick (Voice& v);
    bool bodyActive() const;
    void bodyFx (float* L, float* R, int off, int n);
    void droneOn (uint64_t id, int note, double vel);
    void droneOff (uint64_t id);
    double mBeat = 0, mInc = 0, mSyncT = -1e12; long long mG0 = 0;   // the rhythmic mouth's clock (beats), its step per sample, when the SEQ last synced it   // the sample clock; pressure's multiplier; bend's POSITION offset
    Voice* alloc();
    double noteHz (const Instrument& I, int note) const;
    void tune (Voice& v);
    void release (Voice& v);
    void excNoise (Voice& v, int ex);
    void beginGesture (Voice& v, int g);
    void renderVoice (Voice& v, float* L, float* R, int off, int n);
    // BREATH & AIR (ElementsBreath.cpp)
    double baSemi (const Instrument& I, int note, Voice& v) const;
    void baInit (Voice& v, const Instrument& I);
    void baOn (uint64_t id, int note, double vel);
    bool baOff (uint64_t id);
    void baOn0 (uint64_t id, int note, double vel);
    bool baOff0 (uint64_t id);
    void baControl (Voice& v, const Instrument& I);     // the chain: MACROS -> LANES -> core (+ mouth) -> TRACT -> CHAMBER controls -> TONGUE ON THE PHRASE
    void baControlEl (Voice& v, const Instrument& I);
    void baControlIn (Voice& v, const Instrument& I);
    void baControl0 (Voice& v, const Instrument& I);
    void tractControl (Voice& v, const Instrument& I);
    void chamberControl (Voice& v, const Instrument& I);
    void tonguePhrase (Voice& v, const Instrument& I);
    // LANES (trial 87)
    std::array<double, 8> elM {}, elSv {}; std::array<float, 4096> elRB {}; int elW = 0, elK = 0, elDl = 0, elN = 0; double elG = 1, elGv = 1, elGA = 0, elTr = 1, elMin = 1; bool elUp = false, elSk = false;
    std::array<uint64_t, 16> elIds {}; std::array<int, 16> elNotes {}, elLns {}, elInst {};
    void baRender (Voice& v, float* L, float* R, int off, int n);
    void mouthControl (Voice& v, const Instrument& I);
    double bpHum (Voice& v);
};
} // namespace mosaic::elements
