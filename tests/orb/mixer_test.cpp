// mixer_test : the plugin's ORB mixer with four test tones as the engines (no JUCE)
#include "../../Source/orb/OrbMixer.h"
#include <cmath>
#include <cstdio>
#include <string>
#include <algorithm>
using namespace mosaic::orb;
static int bad = 0;
static void ok (bool c, const char* m, double a = 0, double b = 0, double c2 = 0, double d = 0) { std::printf ("%s %s  [%.4g %.4g %.4g %.4g]\n", c ? "PASS" : "FAIL", m, a, b, c2, d); if (! c) ++bad; }
struct Rig
{
    Mixer M; float in[4][2][128], din[2][2][128], L[128], R[128], dL[128], dR[128]; double t = 0, sr = 48000; double amp[4] { 0.3, 0.3, 0.3, 0.3 }; long long n = 0;
    Rig() { M.prepare (sr); }
    void run (double secs, bool mosaicOn = true, double* outPk = nullptr)
    {
        double pk[4] {}; double rms = 0; int cnt = 0;
        for (int b = 0; b < (int) (secs * sr / 128); ++b)
        {
            for (int e = 0; e < 4; ++e) for (int i = 0; i < 128; ++i) { const double v = amp[e] * std::sin (2 * M_PI * (110 * (e + 1)) * (n + i) / sr); in[e][0][i] = in[e][1][i] = (float) v; }
            for (int k = 0; k < 2; ++k) for (int i = 0; i < 128; ++i) din[k][0][i] = din[k][1][i] = 0;
            const float* const I[4][2] { { in[0][0], in[0][1] }, { in[1][0], in[1][1] }, { in[2][0], in[2][1] }, { in[3][0], in[3][1] } };
            const float* const D[4][2] { { nullptr, nullptr }, { nullptr, nullptr }, { din[0][0], din[0][1] }, { din[1][0], din[1][1] } };
            M.process (I, D, L, R, dL, dR, 128, t, mosaicOn); n += 128; t += 128 / sr;
            for (int i = 0; i < 128; ++i) { rms += L[i] * L[i]; ++cnt; }
        }
        if (outPk) *outPk = std::sqrt (rms / cnt);
        (void) pk;
    }
};
static std::string js (const std::string& orb, const char* on = "{\"w\":true,\"f\":true,\"e\":true}") { return "{\"orb\":" + orb + ",\"on\":" + on + ",\"bpm\":120,\"layers\":{\"A\":{\"fmRatio\":3,\"fmIndex\":2.3,\"pdDepth\":0.35,\"osc\":[{\"wave\":\"saw\",\"fold\":0.2,\"xmod\":0,\"sub\":0.1}]}}}"; }
int main()
{
    { const Snapshot s = parse (js ("{\"on\":true,\"orbit\":true,\"shape\":22,\"size\":2,\"focus\":0.9,\"corners\":[\"e\",\"w\",\"f\",\"m\"],\"osc\":{\"link\":\"A\",\"ratio\":7},\"draw\":[0.1,0.2,0.3]}"));
      ok (s.s.on && s.s.shape == 22 && s.s.size == 1 && s.s.focus == 0.9 && s.s.corners[0] == 'e' && s.s.corners[3] == 'm' && s.s.dn == 1 && s.s.osc.wave == 2 && s.s.osc.ratio == 3 && s.s.osc.index == 2.3 && s.engOn[2],
          "parse: clamps, corners, LINK to layer A's oscillator", s.s.osc.ratio, s.s.osc.wave, s.s.size, s.s.dn);
      const Snapshot d = parse (js ("{\"on\":true,\"corners\":[\"m\",\"m\",\"f\",\"e\"]}")); ok (d.s.corners[1] == 'w', "parse: a corner list that repeats an engine falls back to the default"); }
    { Rig r; r.M.take (parse (js ("{\"on\":true,\"x\":0,\"y\":0,\"focus\":0.5}"))); r.run (0.5);
      ok (std::fabs (r.M.gain (0) - 1) < 1e-3 && r.M.gain (1) < 1e-3 && r.M.gain (2) < 1e-3 && r.M.gain (3) < 1e-3, "top-left corner: MOSAIC alone", r.M.gain (0), r.M.gain (1), r.M.gain (2), r.M.gain (3)); }
    { Rig r; r.M.take (parse (js ("{\"on\":true,\"x\":0.5,\"y\":0.5}"))); r.run (0.5); double p = 0; for (int e = 0; e < 4; ++e) p += r.M.gain (e) * r.M.gain (e);
      ok (std::fabs (p - 1) < 1e-3, "centre: equal power", r.M.gain (0), r.M.gain (1), r.M.gain (2), r.M.gain (3)); }
    { Rig r; r.M.take (parse (js ("{\"on\":true,\"x\":1,\"y\":1,\"focus\":0.5}"))); r.run (0.5); const double before = r.M.gain (3);
      r.amp[3] = 0; r.run (3);
      ok (before > 0.99 && r.M.gain (3) < 1e-3 && r.M.gain (0) + r.M.gain (1) + r.M.gain (2) > 0.9, "ELEMENTS silent for 2 s while the others play: its share goes to them", before, r.M.gain (3), r.M.gain (1), r.M.gain (2));
      r.amp[3] = 0.3; r.run (0.5); ok (r.M.gain (3) > 0.99, "ELEMENTS sounds again: its share comes back", r.M.gain (3)); }
    { Rig r; r.M.take (parse (js ("{\"on\":true,\"x\":0,\"y\":0}", "{\"w\":true,\"f\":true,\"e\":true}"))); r.run (0.5, false);
      ok (r.M.gain (0) < 1e-3 && r.M.gain (1) > 0.4, "MOSAIC replaced (another engine SOLO): its corner's share goes to the others", r.M.gain (0), r.M.gain (1), r.M.gain (2), r.M.gain (3)); }
    { Rig r; r.M.take (parse (js ("{\"on\":true,\"x\":0,\"y\":0}"))); r.run (0.3); r.M.take (parse (js ("{\"on\":false}")));
      ok (r.M.engaged(), "ORB off: the mixer stays on while the gains glide to 1"); r.run (0.3);
      ok (! r.M.engaged() && r.M.gain (1) == 1, "then lets go (the plugin's own summing takes over)", r.M.gain (0), r.M.gain (1)); }
    { Rig r; r.M.take (parse (js ("{\"on\":true,\"orbit\":true,\"shape\":0,\"size\":1,\"div\":6}"))); r.M.clock (0.25);
      double x0 = 1, x1 = 0; for (int i = 0; i < 40; ++i) { r.M.gate (r.t); r.run (0.025); x0 = std::fmin (x0, r.M.point()[0]); x1 = std::fmax (x1, r.M.point()[0]); }
      Orbit O; Settings S = parse (js ("{\"on\":true,\"orbit\":true,\"shape\":0,\"size\":1,\"div\":6}")).s; const double* p = O.at (S, (r.t - 128 / 48000.0 - 0.25) * 2);
      ok (x1 - x0 > 0.9 && std::fabs (p[0] - r.M.point()[0]) < 1e-9, "SEQ playing: the circle follows its beat (one loop per beat at 1/4)", x0, x1, p[0], r.M.point()[0]); }
    // trial 67: SKIN spiral4 (the wells): the point at NORTH's eye (0.5, 0.2) plays the top-left corner's engine alone; on the grid skin it is a blend
    { Rig r; r.M.take (parse (js ("{\"on\":true,\"orbit\":false,\"x\":0.5,\"y\":0.2,\"focus\":0.5,\"skin\":\"spiral4\"}"))); r.run (0.5);
      Rig g; g.M.take (parse (js ("{\"on\":true,\"orbit\":false,\"x\":0.5,\"y\":0.2,\"focus\":0.5}"))); g.run (0.5);
      { double m4[2], ge[4]; const bool act[4] { true, true, true, true }; wellMap (0.5, 0.2, m4); gains (m4[0], m4[1], act, ge, 0.5);
      ok (std::fabs (r.M.gain (0) - ge[0]) < 1e-3 && std::fabs (r.M.gain (1) - ge[1]) < 1e-3 && r.M.gain (0) > 0.95 && std::fabs (g.M.gain (0) - g.M.gain (1)) < 1e-6, "SKIN spiral4: the blend on the turned point (NORTH's eye: the top-left engine; the grid skin: an even blend there)", r.M.gain (0), r.M.gain (1), g.M.gain (0), g.M.gain (1)); } }
    // trial 66 / 69: a SACRED shape and the QUADRUPLE SPIRAL move the point (and the shape index is read, not clamped to the old 22)
    for (int sh : { 23, 25, 33, 34 })
    { Rig r; r.M.take (parse (js ("{\"on\":true,\"orbit\":true,\"shape\":" + std::to_string (sh) + ",\"size\":1,\"div\":6,\"bloom\":0.7,\"breathe\":0.5}")));
      double x0 = 1, x1 = 0; for (int i = 0; i < 40; ++i) { r.run (0.05); x0 = std::min (x0, r.M.point()[0]); x1 = std::max (x1, r.M.point()[0]); }
      Orbit O; Settings S = parse (js ("{\"on\":true,\"orbit\":true,\"shape\":" + std::to_string (sh) + "}")).s;
      ok (x1 - x0 > 0.3 && S.shape == sh, ("SACRED / QUAD shape " + std::to_string (sh) + " moves the point").c_str(), x0, x1); }
    std::printf (bad ? "%d FAILED\n" : "all passed\n", bad);
    return bad;
}
