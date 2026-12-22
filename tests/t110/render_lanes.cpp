// Renders the C++ voice engine's lane outputs (trials 80/87: 0-3 FX, 4-10 Resonant, 11 its gate; 106-109: 12-15 CROSSTALK): args = state.json events.txt seconds seed out.raw (16 floats a frame)
// events.txt lines: on <id> <note> <vel> <layer A|B> <glide> <legato 0|1> <time> | off <id> <time> | bend <v> <time> | mod <v> <time> | sustain <0|1> <time> | clock <anchor>
#include "../../Source/dsp/MosaicVoice.h"
#include <cstdio>
#include <fstream>
#include <sstream>
#include <vector>
using namespace mosaic;
int main (int argc, char** argv)
{
    if (argc < 6) return 1;
    std::ifstream sf (argv[1]); std::stringstream ss; ss << sf.rdbuf();
    auto st = std::make_shared<State> (stateFromJson (json::parse (ss.str())));
    const double secs = atof (argv[3]); const uint32_t seed = (uint32_t) strtoul (argv[4], nullptr, 10);
    VoiceEngine e; e.seed (seed); e.setState (st);
    std::ifstream ef (argv[2]); std::string line;
    while (std::getline (ef, line))
    {
        std::istringstream l (line); std::string k; l >> k; Event ev;
        if (k == "on") { std::string id, lay; int leg; l >> id >> ev.note >> ev.vel >> lay >> ev.glide >> leg >> ev.time; ev.type = EvType::on; ev.id = VoiceEngine::hashId (id.data(), id.size()); ev.layer = lay == "B" ? 1 : 0; ev.legato = leg != 0; e.post (ev); }
        else if (k == "off") { std::string id; l >> id >> ev.time; ev.type = EvType::off; ev.id = VoiceEngine::hashId (id.data(), id.size()); e.post (ev); }
        else if (k == "bend") { l >> ev.value >> ev.time; ev.type = EvType::bend; e.post (ev); }
        else if (k == "mod") { l >> ev.value >> ev.time; ev.type = EvType::mod; e.post (ev); }
        else if (k == "sustain") { int on; l >> on >> ev.time; ev.on = on != 0; ev.type = EvType::sustain; e.post (ev); }
        else if (k == "clock") { double a; l >> a; e.setClockAnchor (a); }
    }
    const int sr = 48000, n = (int) (secs * sr), B = 128;
    std::vector<float> L (B), R (B), out ((size_t) n * VoiceEngine::LANES);
    for (int i = 0; i < n; i += B) { const int m = std::min (B, n - i); e.process (L.data(), R.data(), m, (double) i / sr, sr); for (int k = 0; k < m; ++k) for (int c = 0; c < VoiceEngine::LANES; ++c) out[(size_t) (i + k) * VoiceEngine::LANES + c] = e.lane (c)[k]; }
    FILE* f = fopen (argv[5], "wb"); fwrite (out.data(), 4, out.size(), f); fclose (f);
}
