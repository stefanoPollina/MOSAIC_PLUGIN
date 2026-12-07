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
        elements::Params P; P.inst = elements::instrumentIndex (p["inst"].str); P.excite = p["excite"].str == "rub" ? 1 : p["excite"].str == "breathe" ? 2 : 0;
        P.force = p["force"].num; P.size = p["size"].num; P.material = p["material"].num; P.decay = p["decay"].num; P.level = p["level"].num; P.voices = (int) p["voices"].num;
        elements::Core core (SR, 0x5eed1234u); core.setParams (P);
        const int N = (int) std::lround (C["secs"].num * SR); std::vector<float> L ((size_t) N), R ((size_t) N);
        struct E { long long f; bool on; uint64_t id; int note; double vel; }; std::vector<E> ev;
        for (const auto& e : C["events"].arr) { std::hash<std::string> h; ev.push_back ({ (long long) std::floor (e[0].num * SR + 0.5), e[1].str == "on", h (e[2].str), (int) e[3].num, e[4].num }); }
        size_t q = 0;
        for (int f0 = 0; f0 < N; f0 += 128)
        {
            int pos = 0; const int n = std::min (128, N - f0);
            while (q < ev.size()) { const long long at = ev[q].f - f0; if (at >= n) break; const int k = (int) std::max<long long> (pos, at);
                if (k > pos) { core.render (L.data() + f0, R.data() + f0, pos, k - pos); pos = k; }
                if (ev[q].on) core.noteOn (ev[q].id, ev[q].note, ev[q].vel); else core.noteOff (ev[q].id); ++q; }
            if (pos < n && core.activeVoices() > 0) core.render (L.data() + f0, R.data() + f0, pos, n - pos);
        }
        std::vector<float> o; o.insert (o.end(), L.begin(), L.end()); o.insert (o.end(), R.begin(), R.end());
        const std::string path = std::string (argv[2]) + "/" + C["name"].str + ".f32";
        std::FILE* fp = std::fopen (path.c_str(), "wb"); std::fwrite (o.data(), 4, o.size(), fp); std::fclose (fp);
    }
    return 0;
}
