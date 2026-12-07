// ElementsHost end to end, as PluginProcessor drives it (128-frame quanta, render-clock seconds)
#include "elements/ElementsHost.h"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
using namespace mosaic;
static int fails = 0;
static void check (bool ok, const char* what) { std::printf ("%s  %s\n", ok ? "PASS" : "FAIL", what); if (! ok) ++fails; }
struct Run { double bus = 0, dry = 0; };
// the page's elementsLab, with some keys changed (",\"key\":value" pairs replace the defaults: no duplicate keys)
static std::string lab (const char* extra)
{
    std::vector<std::pair<std::string, std::string>> kv = { { "on", "true" }, { "follow", "\"AB\"" }, { "mode", "\"solo\"" }, { "bus", "true" }, { "voices", "6" }, { "level", "0.8" },
        { "inst", "\"bowl\"" }, { "excite", "\"strike\"" }, { "force", "0.5" }, { "size", "0.5" }, { "material", "0.6" }, { "decay", "0.5" } };
    std::string e = extra; size_t i = 0;
    while ((i = e.find ("\"", i)) != std::string::npos)
    {
        const size_t k2 = e.find ("\"", i + 1), colon = e.find (':', k2), end = e.find (",\"", colon);
        const std::string key = e.substr (i + 1, k2 - i - 1), val = e.substr (colon + 1, end == std::string::npos ? std::string::npos : end - colon - 1);
        for (auto& p : kv) if (p.first == key) p.second = val;
        if (end == std::string::npos) break; i = end + 1;
    }
    std::string s = "{"; for (auto& p : kv) s += (s.size() > 1 ? "," : "") + ("\"" + p.first + "\":" + p.second); return s + "}";
}
static Run play (ElementsHost& h, double sr, double secs, long long& frame, const std::vector<std::pair<double, int>>& ons = {})
{
    Run r; const int Q = (int) std::ceil (secs * sr / 128);
    for (int q = 0; q < Q; ++q)
    {
        float bL[128] {}, bR[128] {}, dL[128] {}, dR[128] {};
        for (auto& o : ons) if (o.first >= frame / sr && o.first < (frame + 128) / sr) { h.noteOn (1, o.second, 100, 0, o.first); h.noteOn (2, o.second, 100, 1, o.first); }
        h.process (bL, bR, dL, dR, frame);
        for (int i = 0; i < 128; ++i) { r.bus = std::max (r.bus, (double) std::abs (bL[i])); r.dry = std::max (r.dry, (double) std::abs (dL[i])); }
        frame += 128;
    }
    return r;
}
int main()
{
    const double sr = 48000; ElementsHost h; h.prepare (sr); long long f = 0;
    h.setPatch (""); auto r = play (h, sr, 0.5, f, { { 0.1, 48 } }); check (r.bus == 0 && r.dry == 0 && ! h.replaces(), "no elementsLab: silent, not SOLO");
    h.setPatch (lab ("")); r = play (h, sr, 1, f, { { f / sr + 0.05, 48 } }); check (r.bus > 0.05 && r.dry == 0 && h.replaces(), "on, SOLO, BUS on: into the FX bus only");
    h.panic(); play (h, sr, 0.1, f);
    // A+B: one key arrives once per layer; it plays once (same peak as a single layer)
    ElementsHost a; a.prepare (sr); a.setPatch (lab ("")); long long fa = 0; float bL[128] {}, bR[128] {}, dL[128] {}, dR[128] {}; a.process (bL, bR, dL, dR, fa); fa += 128;
    ElementsHost b; b.prepare (sr); b.setPatch (lab (",\"follow\":\"A\"")); long long fb = 0; b.process (bL, bR, dL, dR, fb); fb += 128;
    auto ra = play (a, sr, 1, fa, { { 0.05, 48 } }), rb = play (b, sr, 1, fb, { { 0.05, 48 } });
    check (std::abs (ra.bus - rb.bus) < 1e-9, "A+B: a key sent for both layers plays once");
    // FOLLOW B ignores layer A
    ElementsHost c; c.prepare (sr); c.setPatch (lab (",\"follow\":\"B\"")); long long fc = 0; c.process (bL, bR, dL, dR, fc); fc += 128;
    c.noteOn (7, 48, 100, 0, 0.01); auto rc = play (c, sr, 0.5, fc); check (rc.bus == 0, "FOLLOW B: layer A's notes are not played");
    // BUS off: to the master
    h.setPatch (lab (",\"bus\":false,\"mode\":\"blend\"")); r = play (h, sr, 1, f, { { f / sr + 0.05, 50 } }); check (r.dry > 0.05 && r.bus == 0 && ! h.replaces(), "BUS off, BLEND: straight to the master, not SOLO");
    // off: fades out, then silent
    h.setPatch (lab (",\"on\":false")); r = play (h, sr, 0.3, f); auto r2 = play (h, sr, 0.3, f);
    check (r2.bus == 0 && r2.dry == 0 && h.activeVoices() == 0 && ! h.replaces(), "switched off: fades, then silent, no voices");
    // a sample-rate change
    ElementsHost s; s.prepare (44100); s.setPatch (lab ("")); long long fs = 0; auto rs = play (s, 44100, 1, fs, { { 0.05, 48 } }); check (rs.bus > 0.05, "44.1 kHz plays");
    // CPU: six gong voices
    ElementsHost g; g.prepare (sr); g.setPatch (lab (",\"inst\":\"gong\",\"voices\":6")); long long fg = 0;
    std::vector<std::pair<double, int>> six; for (int k = 0; k < 6; ++k) six.push_back ({ 0.01 + k * 0.01, 36 + 5 * k });
    const auto t0 = std::chrono::steady_clock::now(); play (g, sr, 4, fg, six); const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    std::printf ("info  6 gong voices: %.1f %% of one core\n", 100 * secs / 4);
    ElementsHost o; o.prepare (sr); o.setPatch (lab (",\"inst\":\"oceandrum\",\"excite\":\"rub\",\"voices\":6")); long long fo = 0;
    const auto t1 = std::chrono::steady_clock::now(); play (o, sr, 4, fo, six); const double s2 = std::chrono::duration<double> (std::chrono::steady_clock::now() - t1).count();
    std::printf ("info  6 ocean drum voices (rub, the heaviest): %.1f %% of one core\n", 100 * s2 / 4);
    std::printf ("%s\n", fails ? "SOME CHECKS FAILED" : "all checks pass"); return fails ? 1 : 0;
}
