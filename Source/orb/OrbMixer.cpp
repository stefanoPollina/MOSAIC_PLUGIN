// ORB mixer: see OrbMixer.h. The settings are read as the page's orb-core.js sane() reads them.
#include "OrbMixer.h"
#include "../dsp/MiniJson.h"
#include <cmath>

namespace mosaic::orb
{
namespace
{
inline double clampd (double v, double a, double b) { return v < a ? a : v > b ? b : v; }
inline double numv (const json::Value& v, double d) { const double x = v.numOr (d); return x == x && std::isfinite (x) ? x : d; }
int engineIndex (char c) { return c == 'm' ? 0 : c == 'w' ? 1 : c == 'f' ? 2 : c == 'e' ? 3 : -1; }
}

Snapshot parse (const std::string& text)
{
    Snapshot out; const json::Value root = json::parse (text); const json::Value& o = root["orb"]; Settings& q = out.s;
    out.bpm = clampd (numv (root["bpm"], 120), 20, 400);
    out.engOn[0] = root["on"]["w"].truthy(); out.engOn[1] = root["on"]["f"].truthy(); out.engOn[2] = root["on"]["e"].truthy();
    if (! o.isObject()) return out;
    q.on = o["on"].truthy(); q.orbit = o["orbit"].truthy();
    q.x = clampd (numv (o["x"], 0.5), 0, 1); q.y = clampd (numv (o["y"], 0.5), 0, 1);
    q.shape = (int) clampd (std::round (numv (o["shape"], 0)), 0, NSHAPES - 1); q.dir = (int) clampd (std::round (numv (o["dir"], 0)), 0, 2);
    q.div = (int) clampd (std::round (numv (o["div"], 3)), 0, 6); q.step = (int) clampd (std::round (numv (o["step"], 2)), 0, 3); q.motion = o["motion"].truthy() ? 1 : 0;
    q.size = clampd (numv (o["size"], 1), 0, 1); q.rot = clampd (numv (o["rot"], 0), -180, 180); q.tilt = clampd (numv (o["tilt"], 0), -90, 90);
    q.chaos = clampd (numv (o["chaos"], 0), 0, 1); q.glide = clampd (numv (o["glide"], 0.3), 0, 1); q.focus = clampd (numv (o["focus"], 0.5), 0, 1);
    // trial 66: BLOOM, BREATHE, PETALS (the SACRED shapes); trial 67: SKIN (the wells)
    q.bloom = clampd (numv (o["bloom"], 0.5), 0, 1); q.breathe = clampd (numv (o["breathe"], 0), 0, 1);
    { const double pt = numv (o["petals"], 0); q.petals = pt >= 3 ? (int) clampd (std::floor (pt + 0.5), 3, 8) : 0; }
    q.spiral4 = o["skin"].str == "spiral4";
    { const auto& d = o["draw"]; q.dn = 0; if (d.isArray()) { int m = (int) std::min<size_t> (d.arr.size(), 2 * MAXP); m -= m % 2; for (int i = 0; i < m; ++i) q.draw[(size_t) i] = clampd (numv (d.arr[(size_t) i], 0), -1, 1); q.dn = m / 2; } }
    { const auto& p = o["path"]; q.wn = 0; if (p.isArray()) { int m = (int) std::min<size_t> (p.arr.size(), 3 * MAXW); m -= m % 3; for (int i = 0; i < m; ++i) q.path[(size_t) i] = clampd (numv (p.arr[(size_t) i], 0), -1, 1); q.wn = m / 3; } }
    { const auto& c = o["osc"]; Osc& s = q.osc;
      if (c.isObject())
      {
          s.wave = (int) clampd (std::round (numv (c["wave"], 0)), 0, 3); s.ratio = clampd (numv (c["ratio"], 2), 0.25, 8); s.index = clampd (numv (c["index"], 0), 0, 8);
          s.pd = clampd (numv (c["pd"], 0), 0, 1); s.fold = clampd (numv (c["fold"], 0), 0, 1); s.xmod = clampd (numv (c["xmod"], 0), 0, 1); s.sub = clampd (numv (c["sub"], 0), 0, 1); s.phase = clampd (numv (c["phase"], 0.25), 0, 1);
          // LINK: MOSAIC layer A or B's oscillator, as it is now (the page's linkOsc)
          const std::string link = c["link"].str;
          if ((link == "A" || link == "B") && root["layers"][link].isObject())
          {
              const auto& L = root["layers"][link]; const auto& o0 = L["osc"].isArray() && ! L["osc"].arr.empty() ? L["osc"].arr[0] : json::Value(); const std::string w = o0["wave"].str.empty() ? "sine" : o0["wave"].str;
              s.wave = w == "triangle" ? 1 : w == "saw" ? 2 : (w == "square" || w == "pulse") ? 3 : 0; s.ratio = clampd (numv (L["fmRatio"], s.ratio), 0.25, 8); s.index = clampd (numv (L["fmIndex"], s.index), 0, 8);
              s.pd = clampd (numv (L["pdDepth"], s.pd), 0, 1); s.fold = clampd (numv (o0["fold"], 0), 0, 1); s.xmod = clampd (numv (o0["xmod"], 0), 0, 1); s.sub = clampd (numv (o0["sub"], 0), 0, 1);
          }
      } }
    { const auto& c = o["corners"]; bool ok = c.isArray() && c.arr.size() == 4; bool seen[4] {};
      if (ok) for (int k = 0; k < 4; ++k) { const std::string e = c.arr[(size_t) k].str; const int i = e.size() == 1 ? engineIndex (e[0]) : -1; if (i < 0 || seen[i]) { ok = false; break; } seen[i] = true; q.corners[(size_t) k] = e[0]; }
      if (! ok) q.corners = { 'm', 'w', 'f', 'e' }; }
    return out;
}

void Mixer::prepare (double sampleRate) { sr = sampleRate; a = 1 - std::exp (-1 / (0.015 * sr)); }

void Mixer::take (const Snapshot& snap)
{
    const bool was = S.on; const int sh = S.shape; S = snap.s; for (int i = 0; i < 3; ++i) engOn[i] = snap.engOn[i]; bpm = snap.bpm;
    // a drawn path or wavetable path that changed goes into the path; a new shape starts the path again (as the page)
    double ds = 0; for (int i = 0; i < 2 * S.dn; ++i) ds += S.draw[(size_t) i] * (i + 1);
    double ps = 0; for (int i = 0; i < 3 * S.wn; ++i) ps += S.path[(size_t) i] * (i % 97 + 1);
    if (S.dn != drawN || ds != drawSum) { R.setDraw (S); drawN = S.dn; drawSum = ds; }
    if (S.wn != pathN || ps != pathSum) { R.setPath (S); pathN = S.wn; pathSum = ps; }
    if (S.shape != sh) R.reset();
    if (S.on) fading = false; else if (was) fading = true;
}

void Mixer::noteOn (double now)
{
    if (S.on && now - lastGate > 1.5 && now - lastKey > 4) { t0 = now; R.reset(); }
    lastKey = now;
}

double Mixer::beatAt (double t) const
{
    if (anchorT >= 0 && t - lastGate < 1.5) return std::fmax (0.0, (t - anchorT) * bpm / 60);   // the SEQ plays: its beat
    return std::fmax (0.0, (t - t0) * bpm / 60);
}

void Mixer::process (const float* const in[4][2], const float* const din[4][2], float* L, float* R2, float* dL, float* dR, int n, double now, bool mosaicOn)
{
    // each engine's level before its gain (is it sounding?)
    for (int e = 0; e < 4; ++e)
    {
        float m = 0; for (int i = 0; i < n; ++i) { const float v = std::fabs (in[e][0][i]) + std::fabs (in[e][1][i]); if (v > m) m = v; }
        if (din[e][0]) for (int i = 0; i < n; ++i) { const float v = std::fabs (din[e][0][i]) + std::fabs (din[e][1][i]); if (v > m) m = v; }
        lvl[e] = 0.5 * m; if (lvl[e] > 1e-4) lastHeard[e] = now;
    }
    if (S.on)
    {
        if (! wasOn) { t0 = now; R.reset(); wasOn = true; for (int e = 0; e < 4; ++e) lastHeard[e] = now; }
        const double* p = R.at (S, beatAt (now)); pt[0] = p[0]; pt[1] = p[1];
        bool active[4]; double gc[4];
        for (int k = 0; k < 4; ++k)
        {
            const int e = engineIndex (S.corners[(size_t) k]);
            bool on = e == 0 ? mosaicOn : engOn[e - 1], others = false;
            for (int j = 0; j < 4; ++j) if (j != e && lvl[j] > 3e-3) others = true;
            if (on && others && now - lastHeard[e] > 2) on = false;   // on but silent while another plays: its share goes to the others
            active[k] = on;
        }
        if (S.spiral4) { double m4[2]; wellMap (pt[0], pt[1], m4); gains (m4[0], m4[1], active, gc, S.focus); }   // trial 67: the wells: the blend on the turned point
        else gains (pt[0], pt[1], active, gc, S.focus);
        for (int k = 0; k < 4; ++k) gT[engineIndex (S.corners[(size_t) k])] = gc[k];
    }
    else { wasOn = false; for (int e = 0; e < 4; ++e) gT[e] = 1; }
    for (int i = 0; i < n; ++i)
    {
        double l = 0, r = 0, xl = 0, xr = 0;
        for (int e = 0; e < 4; ++e)
        {
            g[e] += (gT[e] - g[e]) * a;
            l += g[e] * in[e][0][i]; r += g[e] * in[e][1][i];
            if (din[e][0]) { xl += g[e] * din[e][0][i]; xr += g[e] * din[e][1][i]; }
        }
        L[i] = (float) l; R2[i] = (float) r; dL[i] = (float) xl; dR[i] = (float) xr;
    }
    if (fading) { bool done = true; for (int e = 0; e < 4; ++e) if (std::fabs (g[e] - 1) > 1e-4) done = false; if (done) { fading = false; for (int e = 0; e < 4; ++e) g[e] = 1; } }
}
}
