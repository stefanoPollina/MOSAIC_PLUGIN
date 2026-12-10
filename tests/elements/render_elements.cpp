// render_elements cases.json outdir : each case through the C++ engine (ElementsCore), split at events as the page's worklet does
#include "elements/ElementsCore.h"
#include "dsp/MiniJson.h"
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <vector>
using namespace mosaic;
int main (int argc, char** argv)
{
    if (argc < 3) { std::fprintf (stderr, "usage: render_elements cases.json outdir\n"); return 1; }
    std::ifstream f (argv[1]); std::stringstream ss; ss << f.rdbuf(); const auto cases = json::parse (ss.str());
    for (size_t c = 0; c < cases.size(); ++c)
    {
        const auto& C = cases[c]; const auto& p = C["params"]; const double SR = 48000;
        auto apply = [] (elements::Params P, const json::Value& p)
        {
            auto d = [&] (const char* k, double& x) { if (p[k].type == json::Value::Number) x = p[k].num; };
            if (p["inst"].type == json::Value::String) P.inst = elements::instrumentIndex (p["inst"].str);
            const std::string e = p["excite"].str, m = p["mallet"].str;
            if (! e.empty()) P.excite = e == "flam" ? 1 : e == "roll" ? 2 : e == "rub" ? 3 : e == "scrape" ? 4 : e == "breathe" ? 5 : e == "blow" ? 6 : e == "swell" ? 7 : e == "sigh" ? 8 : e == "pulse" ? 9 : e == "cascade" ? 10 : 0;
            if (! m.empty()) P.mallet = m == "felt" ? 1 : m == "rubber" ? 2 : m == "wood" ? 3 : m == "hand" ? 4 : m == "finger" ? 5 : 0;
            d ("force", P.force); d ("rate", P.rate); d ("size", P.size); d ("material", P.material); d ("decay", P.decay); d ("position", P.position);
            d ("damp", P.damp); d ("beat", P.beat); d ("water", P.water); d ("level", P.level);
            if (p["octave"].type == json::Value::Number) P.octave = (int) p["octave"].num;
            if (p["voices"].type == json::Value::Number) P.voices = (int) p["voices"].num;
            const std::string hd = p["hold"].str;
            if (! hd.empty()) P.hold = hd == "none" ? -1 : hd == "roll" ? 2 : hd == "rub" ? 3 : hd == "scrape" ? 4 : hd == "breathe" ? 5 : -2;
            if (p["repeat"].type == json::Value::Number) P.repeat = p["repeat"].num != 0;
            if (p["cutoff"].type == json::Value::Number) P.cutoff = p["cutoff"].num;
            if (p["snap"].type == json::Value::Number) P.snap = p["snap"].num != 0; else if (p["snap"].type == json::Value::Bool) P.snap = p["snap"].b;
            if (p["tonic"].type == json::Value::Number) P.tonic = (int) p["tonic"].num;
            if (p["mouth"].type == json::Value::Number) P.mouth = p["mouth"].num != 0; else if (p["mouth"].type == json::Value::Bool) P.mouth = p["mouth"].b;
            if (p["mDiv"].type == json::Value::Number) P.mDiv = (int) p["mDiv"].num;
            if (p["mLen"].type == json::Value::Number) P.mLen = (int) p["mLen"].num;
            if (p["bpm"].type == json::Value::Number) P.bpm = p["bpm"].num;
            if (p["mPat"].isArray()) for (size_t i = 0; i < 16 && i < p["mPat"].arr.size(); ++i) P.mPat[i] = (int) p["mPat"].arr[i].num;
            if (p["reso"].type == json::Value::Number) P.reso = p["reso"].num;
            for (auto [k, d] : { std::pair<const char*, double*> { "holdT", &P.holdT }, { "repeatT", &P.repeatT }, { "pressDepth", &P.pressDepth }, { "bendDepth", &P.bendDepth }, { "air", &P.air }, { "overblow", &P.overblow }, { "vibrato", &P.vibrato }, { "vowel", &P.vowel }, { "growl", &P.growl } })
                if (p[k].type == json::Value::Number) *d = p[k].num;
            return P;
        };
        elements::Params P = apply (elements::Params(), p);
        elements::Core core (SR, 0x5eed1234u); core.setParams (P);
        const int N = (int) std::lround (C["secs"].num * SR); std::vector<float> L ((size_t) N), R ((size_t) N);
        struct E { long long f; int type; uint64_t id; int note; double vel; json::Value p; }; std::vector<E> ev;   // type 0 on, 1 off, 2 params
        for (const auto& e : C["events"].arr)
        {
            std::hash<std::string> h; const int t = e[1].str == "on" ? 0 : e[1].str == "params" ? 2 : e[1].str == "expr" ? 3 : e[1].str == "sync" ? 4 : 1;
            ev.push_back ({ (long long) std::floor (e[0].num * SR + 0.5), t, t >= 2 ? 0 : h (e[2].str), (int) e[3].num, t == 4 ? e[2].num : e[4].num, t >= 2 && t != 4 ? e[2] : json::Value() });
        }
        size_t q = 0;
        for (int f0 = 0; f0 < N; f0 += 128)
        {
            int pos = 0; const int n = std::min (128, N - f0);
            while (q < ev.size()) { const long long at = ev[q].f - f0; if (at >= n) break; const int k = (int) std::max<long long> (pos, at);
                if (k > pos) { core.render (L.data() + f0, R.data() + f0, pos, k - pos); pos = k; }
                if (ev[q].type == 0) core.noteOn (ev[q].id, ev[q].note, ev[q].vel); else if (ev[q].type == 2) { P = apply (P, ev[q].p); core.setParams (P); }
                else if (ev[q].type == 4) core.mouthSync (ev[q].vel);
                else if (ev[q].type == 3) { if (ev[q].p["press"].type == json::Value::Number) core.setPressure (ev[q].p["press"].num); if (ev[q].p["bend"].type == json::Value::Number) core.setBend (ev[q].p["bend"].num); }
                else core.noteOff (ev[q].id); ++q; }
            if (pos < n) { if (core.activeVoices() > 0) core.render (L.data() + f0, R.data() + f0, pos, n - pos); else core.idle (n - pos); }
        }
        std::vector<float> o; o.insert (o.end(), L.begin(), L.end()); o.insert (o.end(), R.begin(), R.end());
        const std::string path = std::string (argv[2]) + "/" + C["name"].str + ".f32";
        std::FILE* fp = std::fopen (path.c_str(), "wb"); std::fwrite (o.data(), 4, o.size(), fp); std::fclose (fp);
    }
    return 0;
}
