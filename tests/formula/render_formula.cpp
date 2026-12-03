// render_formula cases.json outdir : the converted Formula processor, driven exactly as tests/formula/chrome_render.py drives the page's
#include "../../Source/formula/FormulaRuntime.h"
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
using namespace jsrt;
int main (int argc, char** argv)
{
    if (argc < 3) return 1;
    std::ifstream f (argv[1]); std::stringstream ss; ss << f.rdbuf();
    flab::flab_sampleRate = 48000; flab::initGlobals();
    V cases = jsonToV (ss.str());
    const int K_name = sid ("name"), K_secs = sid ("secs"), K_events = sid ("events"), K_port = sid ("port"), K_onmessage = sid ("onmessage"), K_data = sid ("data"), K_process = sid ("process");
    for (auto& c : iterate (cases))
    {
        const std::string name = toStr (getS (c, K_name)); const int N = (int) std::lround (num (getS (c, K_secs)) * 48000);
        std::vector<V> ev = iterate (getS (c, K_events)); size_t e = 0;
        V lab = flab::newLab();
        V L = f32 (128), R = f32 (128), out = arr ({ arr ({ L, R }) }), in = arr();
        std::vector<float> res ((size_t) N * 2);
        for (int fr = 0; fr < N; fr += 128)
        {
            flab::flab_currentTime = fr / 48000.0;
            while (e < ev.size() && num (getI (ev[e], 0)) <= fr) { V port = getS (lab, K_port); call (getS (port, K_onmessage), port, { jsrt_mkobj ({ { K_data, getI (ev[e], 1) } }) }); ++e; }
            callMethod (lab, K_process, { in, out });
            auto* l = asF32 (L); auto* r = asF32 (R);
            for (int i = 0; i < 128 && fr + i < N; ++i) { res[(size_t) (fr + i) * 2] = l->a[(size_t) i]; res[(size_t) (fr + i) * 2 + 1] = r->a[(size_t) i]; }
        }
        FILE* o = fopen ((std::string (argv[2]) + "/" + name + ".f32").c_str(), "wb"); fwrite (res.data(), 4, res.size(), o); fclose (o);
        std::printf ("%s done\n", name.c_str());
    }
}
