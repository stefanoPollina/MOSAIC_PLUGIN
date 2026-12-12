// ORB mixer (trial 60): with ORB on, each engine renders on its own and the point decides how much of each is heard,
// as the page's orb.js does with one gain after each engine's output. No JUCE, no allocation in process().
//  - settings: parse() on the message thread reads {orb, layers (for LINK), on: {w, f, e}, bpm} into a Settings snapshot;
//    the audio thread takes it with take() (a plain copy of fixed-size arrays).
//  - the beat: the page SEQ's while it plays (its clock anchor and its gates), otherwise ORB's own clock, from ORB on or the
//    first key after a pause of 4 s (as the page).
//  - the gains: OrbCore's gains() at the point (FOCUS, equal power) over the engines that are on and sounding (one silent for
//    2 s while another plays gives up its share), glided per sample (~15 ms); turned off, they glide to 1 and then the mixer
//    lets go (the plugin goes back to its own summing, bit for bit).
#pragma once
#include "OrbCore.h"
#include <string>

namespace mosaic::orb
{
struct Snapshot { Settings s; bool engOn[3] { false, false, false }; double bpm = 120; };   // engOn: WT, FORMULA, ELEMENTS (MOSAIC: on unless one replaces it)

Snapshot parse (const std::string& json);   // message thread

class Mixer
{
public:
    void prepare (double sampleRate);
    void take (const Snapshot& snap);           // audio thread, at the quantum's start
    bool engaged() const { return S.on || fading; }
    void clock (double anchor) { anchorT = anchor; }
    void gate (double t) { lastGate = t; }
    void noteOn (double now);
    // in[k]: the engine's L R (k: 0 MOSAIC, 1 WT, 2 FORMULA, 3 ELEMENTS); din[k]: its master-added L R (or null). mosaicOn: no engine replaces it.
    void process (const float* const in[4][2], const float* const din[4][2], float* L, float* R, float* dL, float* dR, int n, double now, bool mosaicOn);
    const double* point() const { return pt; }
    double gain (int engine) const { return g[engine]; }
private:
    double beatAt (double t) const;
    Settings S; bool engOn[3] { false, false, false }; double bpm = 120, sr = 48000, a = 0;
    Orbit R; bool fading = false, wasOn = false; double t0 = 0, lastKey = -1e9, anchorT = -1, lastGate = -1e9;
    double g[4] { 1, 1, 1, 1 }, gT[4] { 1, 1, 1, 1 }, lastHeard[4] { 0, 0, 0, 0 }, lvl[4] {}, pt[2] { 0.5, 0.5 };
    int drawN = -1, pathN = -1; double drawSum = 0, pathSum = 0; int shapeWas = -1;
};
}
