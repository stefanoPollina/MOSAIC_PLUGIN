// render_ct dir : each case through the C++ Crosstalk, gains - 1 for the 4 engines (float32), as render_js.js
#include "dsp/Crosstalk.h"
#include "dsp/MiniJson.h"
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <vector>
using namespace mosaic;
int main (int argc, char** argv)
{
    const std::string dir = argv[1]; std::ifstream f (dir + "/cases.json"); std::stringstream ss; ss << f.rdbuf(); const auto cases = json::parse (ss.str()); const double SR = 48000;
    for (size_t c = 0; c < cases.size(); ++c)
    {
        const auto& C = cases[c]; const int N = (int) std::lround (C["secs"].num * SR);
        std::vector<float> in ((size_t) N * 12); { std::FILE* fp = std::fopen ((dir + "/" + C["name"].str + ".in.f32").c_str(), "rb"); std::fread (in.data(), 4, in.size(), fp); std::fclose (fp); }
        json::Value wrap; wrap.type = json::Value::Object; wrap.obj["crosstalk"] = C["x"];
        const State S = stateFromJson (wrap);
        Crosstalk ct; ct.prepare (SR); ct.set (S.ct, C["bpm"].num);
        std::vector<float> out ((size_t) N * 4); size_t si = 0; const auto& seq = C["seq"];
        for (int f0 = 0; f0 < N; f0 += 128)
        {
            const int n = std::min (128, N - f0);
            while (si < seq.size() && seq[si][1].num < (f0 + 128) / SR + 0.1) { const auto& e = seq[si++]; ct.seqStep ((int) e[0].num, e[1].num, e[2].type == json::Value::Number ? e[2].num : NAN, e[3].truthy(), e[4].num); }
            const float* eng[4][2]; for (int k = 0; k < 4; ++k) { eng[k][0] = in.data() + (size_t) (2 * k) * N + f0; eng[k][1] = in.data() + (size_t) (2 * k + 1) * N + f0; }
            const float* ln[4]; for (int k = 0; k < 4; ++k) ln[k] = in.data() + (size_t) (8 + k) * N + f0;
            ct.process (eng, ln, n, f0 / SR);
            for (int k = 0; k < 4; ++k) for (int i = 0; i < n; ++i) out[(size_t) k * N + f0 + i] = ct.gain (k)[i] - 1.0f;
        }
        std::FILE* fp = std::fopen ((dir + "/" + C["name"].str + ".c.f32").c_str(), "wb"); std::fwrite (out.data(), 4, out.size(), fp); std::fclose (fp);
    }
}
