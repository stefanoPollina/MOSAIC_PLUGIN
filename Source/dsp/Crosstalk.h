// CROSSTALK (trials 106, 109): the page's mosaic-crosstalk worklet. Each quantum it hears the four engines (m w f e), the synth's lane
// channels (pattern values, step marks and numbers) and the SEQ's steps, and gives each engine a gain; DYNAMICS' lookahead delays a target.
#pragma once
#include "MosaicState.h"
#include <array>
#include <vector>

namespace mosaic
{
class Crosstalk
{
public:
    void prepare (double sampleRate);
    void set (const CtConf& c, double bpm);                 // the page posts sane(state.crosstalk) and the SEQ's bpm on every state
    void seqStep (int index, double time, double dur, bool on, double vel);   // the SEQ's fire(): a step with the time it plays
    bool active() const { return conf.present && (conf.s[0].on || conf.s[1].on); }
    // in: [4][2] engine buffers (nullptr: silent), lanes: 4 channels (12-15 of the voice). Writes gain[4][n] (1 = untouched).
    void process (const float* const in[4][2], const float* const* lanes, int n, double now);
    const float* gain (int engine) const { return g[(size_t) engine].data(); }
    // DYNAMICS' lookahead on an engine's buffers (the page's DelayNode, its time eased over 20 ms), then the gain; both in place
    void apply (int engine, float* L, float* R, float* L2, float* R2, int n);   // L2 / R2: the engine's second path (dry), or nullptr
    struct Meter { double k[2], r[2]; int i[2]; bool fresh; };
    Meter meter() const { return mtr; }
private:
    double sr = 48000, bpm = 120; CtConf conf;
    double pk[2] {}, y[2] {}, ht[2] { 1e9, 1e9 }, cur[2] { 1, 1 }, hc[2] {}, mk[2] {}, mr[2] { 1, 1 }; int arm[2] { 1, 1 }, mb = 0;
    double stT[2] { 1e9, 1e9 }, stD[2] { 0.125, 0.125 }, stA[2] {}, lastT[2] { -1, -1 }; int idx[2] { -1, -1 }, trig[2] {};
    struct Ev { int i; double t, dur, v; bool on; }; std::vector<Ev> q;
    std::array<std::array<float, 128>, 4> g {};
    struct Delay { std::vector<float> c[4]; int w = 0; double d = 0, target = 0; } dl[4];
    Meter mtr {};
    void fire (int k, double depth, double dur, int index, double now);
};
} // namespace mosaic
