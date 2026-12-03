// host_test labs.txt : FormulaHost end to end (one formulaLab JSON per line): patch, notes, follow, solo, BUS on/off, panic, CPU
#include "../../Source/formula/FormulaHost.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>
static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; std::printf ("  FAIL: " __VA_ARGS__); std::printf ("\n"); } } while (0)
struct Run { double peakBus = 0, peakDry = 0; bool nan = false; double secs = 0; };
static Run render (mosaic::FormulaHost& h, int quanta)
{
    Run r; float bl[128], br[128], dl[128], dr[128];
    auto t0 = std::chrono::steady_clock::now();
    for (int q = 0; q < quanta; ++q)
    {
        std::fill (bl, bl + 128, 0.f); std::fill (br, br + 128, 0.f); std::fill (dl, dl + 128, 0.f); std::fill (dr, dr + 128, 0.f);
        h.process (bl, br, dl, dr);
        for (int i = 0; i < 128; ++i)
        {
            if (! std::isfinite (bl[i] + br[i] + dl[i] + dr[i])) r.nan = true;
            r.peakBus = std::max (r.peakBus, (double) std::max (std::abs (bl[i]), std::abs (br[i])));
            r.peakDry = std::max (r.peakDry, (double) std::max (std::abs (dl[i]), std::abs (dr[i])));
        }
    }
    r.secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    return r;
}
static std::string with (std::string j, const std::string& key, const std::string& val)   // set a top-level key (the test patches are flat at the top)
{
    const std::string k = "\"" + key + "\":"; auto p = j.find (k);
    if (p == std::string::npos) return "{" + k + val + "," + j.substr (1);
    auto e = p + k.size(); auto q = j.find_first_of (",}", e);
    return j.substr (0, e) + val + j.substr (q);
}
int main (int argc, char** argv)
{
    if (argc < 2) return 1;
    std::ifstream f (argv[1]); std::vector<std::string> labs; for (std::string l; std::getline (f, l);) if (! l.empty()) labs.push_back (l);
    mosaic::FormulaHost h; h.prepare (48000);
    const int Q1s = 375;
    { auto r = render (h, 10); CHECK (r.peakBus == 0 && r.peakDry == 0, "silent without a patch"); CHECK (! h.replaces(), "nothing replaced without a patch"); }
    double worst = 0;
    for (size_t n = 0; n < labs.size(); ++n)
    {
        const auto& j = labs[n]; const std::string name = "preset" + std::to_string (n);
        h.setPatch (j, 120, 24, name);
        auto r0 = render (h, 4);
        CHECK (r0.peakBus + r0.peakDry < 1e-6, "%s silent before a note (%g)", name.c_str(), r0.peakBus + r0.peakDry);
        CHECK (! h.replaces(), "%s is BLEND: Mosaic keeps playing", name.c_str());
        h.noteOn (1, 48, 0);
        auto r1 = render (h, 2 * Q1s);
        h.noteOn (2, 48, 1);   // layer B: these presets follow A only
        CHECK (h.activeVoices() == 1, "%s follows A only (voices %d)", name.c_str(), h.activeVoices());
        h.noteOff (1);
        auto r2 = render (h, Q1s);
        const double cpu = r1.secs / 2.0;
        worst = std::max (worst, cpu);
        std::printf ("%-9s peak %.3f  dry %s  cpu %.1f%%  tail %.4f\n", name.c_str(), std::max (r1.peakBus, r1.peakDry), r1.peakDry > 0 ? "yes" : "no", cpu * 100, std::max (r2.peakBus, r2.peakDry));
        CHECK (! r1.nan && ! r2.nan, "%s finite", name.c_str());
        CHECK (r1.peakDry > 1e-3, "%s sounds on the master path (BUS off)", name.c_str());
        CHECK (r1.peakBus == 0, "%s nothing on the FX bus with BUS off", name.c_str());
        CHECK (r1.peakDry <= 1.05, "%s the limiter holds (%g)", name.c_str(), r1.peakDry);
    }
    // BUS on, SOLO, 4 voices, A+B, abs keys, panic, then a patch without Formula
    {
        std::string j = with (with (with (with (with (labs[0], "bus", "true"), "mode", "\"solo\""), "voices", "4"), "follow", "\"A+B\""), "keys", "\"abs\"");
        h.setPatch (j, 120, 24, "busSolo"); render (h, 1);
        CHECK (h.replaces(), "SOLO replaces Mosaic's voices");
        h.noteOn (10, 60, 0); h.noteOn (11, 64, 1); h.noteOn (12, 67, 0); render (h, 1);   // the count is published by process
        CHECK (h.activeVoices() == 3, "three notes on four voices (%d)", h.activeVoices());
        auto r = render (h, Q1s);
        CHECK (r.peakBus > 1e-3 && r.peakDry == 0, "BUS on: into the FX bus only (bus %g dry %g)", r.peakBus, r.peakDry);
        std::printf ("4 voices, 3 notes: cpu %.1f%%\n", r.secs * 100);
        h.noteOn (13, 70, 0); h.noteOn (14, 72, 0); render (h, 1);   // a fifth note steals the oldest
        CHECK (h.activeVoices() == 4, "voice stealing keeps four (%d)", h.activeVoices());
        h.panic(); render (h, 1); CHECK (h.activeVoices() == 0, "panic clears");
        h.setPatch ("", 120, 24, "Init Saw"); render (h, 2);
        CHECK (! h.replaces(), "a patch without Formula switches it off");
        h.noteOn (20, 60, 0); render (h, 1); CHECK (h.activeVoices() == 0, "off: no notes taken");
        auto q = render (h, 2 * Q1s); auto q2 = render (h, 10);
        CHECK (q2.peakBus < 1e-4 && q2.peakDry < 1e-4, "off: fades to silence (%g)", q2.peakBus);
    }
    // sample-rate change keeps the patch
    { h.prepare (44100); h.noteOn (30, 48, 0); auto r = render (h, Q1s); CHECK (r.peakBus == 0 && r.peakDry < 1e-4, "still off after prepare"); }
    std::printf ("worst single-voice cpu %.1f%%   %s (%d failures)\n", worst * 100, fails ? "FAILED" : "ALL OK", fails);
    return fails ? 1 : 0;
}
