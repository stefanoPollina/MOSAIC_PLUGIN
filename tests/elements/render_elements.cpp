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
            if (p["bpm"].type == json::Value::Number) P.bpm = p["bpm"].num;
            if (p["human"].type == json::Value::Number) P.human = p["human"].num;
            if (p["mCycle"].type == json::Value::Number) P.mCycle = p["mCycle"].num;
            if (p["mPos"].isArray() && p["mDur"].isArray() && p["mCode"].isArray())
            {
                auto at = [] (const json::Value& a, size_t i, double d) { return a.isArray() && i < a.arr.size() && a.arr[i].type == json::Value::Number ? a.arr[i].num : d; };
                int n = 0;
                for (size_t i = 0; i < 32 && i < p["mPos"].arr.size(); ++i, ++n)
                { P.mPos[i] = at (p["mPos"], i, 0); P.mDur[i] = at (p["mDur"], i, 0.25); P.mCode[i] = (int) std::lround (at (p["mCode"], i, 0));
                  P.mVel[i] = at (p["mVel"], i, 0.85); P.mGl[i] = at (p["mGl"], i, 0.02); P.mVox[i] = at (p["mVox"], i, -99); P.mBend[i] = at (p["mBend"], i, 0); }
                P.mN = n;
            }
            if (p["reso"].type == json::Value::Number) P.reso = p["reso"].num;
            // trial 61
            if (p["bright"].type == json::Value::Number) P.bright = p["bright"].num != 0; else if (p["bright"].type == json::Value::Bool) P.bright = p["bright"].b;
            if (p["fur"].type == json::Value::Number) P.fur = p["fur"].num != 0; else if (p["fur"].type == json::Value::Bool) P.fur = p["fur"].b;
            d ("heat", P.heat); d ("wet", P.wet); d ("hide", P.hide); d ("lowAmt", P.lowAmt); d ("skin", P.skin); d ("presence", P.presence); d ("warmth", P.warmth); d ("tail", P.tail); d ("droneLvl", P.droneLvl);
            { const std::string b = p["back"].str; if (! b.empty()) P.back = b == "brace" ? 1 : b == "lacing" ? 2 : b == "rattle" ? 3 : 0; }
            { const std::string lo = p["low"].str; if (! lo.empty()) P.low = lo == "808" ? 1 : lo == "kick" ? 2 : lo == "sub" ? 3 : lo == "bass" ? 4 : 0; }
            for (auto [k, dd] : { std::pair<const char*, int*> { "drone1", &P.drone1 }, { "drone2", &P.drone2 } }) { const std::string x = p[k].str; if (! x.empty()) *dd = x == "off" ? 0 : x == "tonic" ? 1 : x == "oct" ? 2 : 3; }
            for (auto [k, d] : { std::pair<const char*, double*> { "holdT", &P.holdT }, { "repeatT", &P.repeatT }, { "pressDepth", &P.pressDepth }, { "bendDepth", &P.bendDepth }, { "air", &P.air }, { "overblow", &P.overblow }, { "vibrato", &P.vibrato }, { "vowel", &P.vowel }, { "growl", &P.growl } })
                if (p[k].type == json::Value::Number) *d = p[k].num;
            // trials 63, 64, 69: the rhythm (the arrays the page read), GHOST, RUN WITH SEQ, KICK ON CENTRE
            auto bl = [&] (const char* k, bool& x) { if (p[k].type == json::Value::Number) x = p[k].num != 0; else if (p[k].type == json::Value::Bool) x = p[k].b; };
            bl ("rhythm", P.rhythm); bl ("rSeq", P.rSeq); bl ("rLowC", P.rLowC);
            d ("rHuman", P.rHuman); d ("rAccel", P.rAccel); d ("rTimer", P.rTimer); d ("rCall", P.rCall); d ("rCycle", P.rCycle); d ("rGhost", P.rGhost); d ("rGhLvl", P.rGhLvl); d ("rGhFeel", P.rGhFeel);
            if (p["rGhDiv"].type == json::Value::Number) P.rGhDiv = (int) p["rGhDiv"].num;
            // trials 85-88
            bl ("tract", P.tract); bl ("duo", P.duo);
            d ("tension", P.tension); d ("tongue", P.tongue); d ("glottis", P.glottis); d ("cheek", P.cheek); d ("flare", P.flare); d ("glue", P.glue);
            d ("pgMouth", P.pgMouth); d ("pgFeel", P.pgFeel);
            d ("mPulse", P.mPulse); d ("mFeel", P.mFeel); d ("mChamber", P.mChamber); d ("mBreath", P.mBreath); d ("mVoice", P.mVoice); d ("mSpace", P.mSpace);
            if (p["vInt"].type == json::Value::Number) P.vInt = (int) std::floor (p["vInt"].num + 0.5);
            if (p["rNote"].type == json::Value::Number) P.rNote = (int) std::floor (p["rNote"].num + 0.5);
            if (p["rPos"].isArray() && p["rMs"].isArray() && p["rVel"].isArray() && p["rZone"].isArray() && p["rKind"].isArray())
            {
                int n = 0; P.rHas = true;
                for (size_t i = 0; i < (size_t) elements::Params::RY_MAX && i < p["rPos"].arr.size(); ++i, ++n)
                { P.rPos[i] = p["rPos"][i].num; P.rMs[i] = p["rMs"][i].num; P.rVel[i] = p["rVel"][i].num; P.rZone[i] = p["rZone"][i].num; P.rKind[i] = (int) p["rKind"][i].num; }
                P.rN = n;
            }
            return P;
        };
        elements::Params P = apply (elements::Params(), p);
        elements::Core core (SR, 0x5eed1234u); core.setParams (P);
        const int N = (int) std::lround (C["secs"].num * SR); std::vector<float> L ((size_t) N), R ((size_t) N);
        struct E { long long f; int type; uint64_t id; int note; double vel; json::Value p; }; std::vector<E> ev;   // type 0 on, 1 off, 2 params
        for (const auto& e : C["events"].arr)
        {
            std::hash<std::string> h; const int t = e[1].str == "on" ? 0 : e[1].str == "params" ? 2 : e[1].str == "expr" ? 3 : e[1].str == "sync" ? 4 : e[1].str == "line" ? 5 : e[1].str == "lanes" ? 6 : 1;
            ev.push_back ({ (long long) std::floor (e[0].num * SR + 0.5), t, t >= 2 ? 0 : e[2].str == "seq" ? elements::Core::SEQ_ID : h (e[2].str), t >= 2 ? 0 : (int) e[3].num, t == 4 || t == 5 ? e[2].num : t >= 2 ? 0 : e[4].num, t >= 2 && t != 4 && t != 5 ? e[2] : json::Value() });
        }
        size_t q = 0; bool lanes = false; double lm[7] = {}, gd = 0; long long gp = 1; std::vector<float> lb (8 * 128); const float* li[8];
        for (int f0 = 0; f0 < N; f0 += 128)
        {
            int pos = 0; const int n = std::min (128, N - f0);
            if (lanes)
            {
                for (int k = 0; k < 7; ++k) { for (int i = 0; i < n; ++i) lb[(size_t) (k * 128 + i)] = (float) lm[k]; li[k] = lb.data() + k * 128; }
                for (int i = 0; i < n; ++i) lb[(size_t) (7 * 128 + i)] = ((f0 + i) % gp) >= gp / 2.0 ? (float) -gd : 0.0f;
                li[7] = lb.data() + 7 * 128; core.elIn (li, 8, n);
            }
            else core.elIn (nullptr, 0, n);
            while (q < ev.size()) { const long long at = ev[q].f - f0; if (at >= n) break; const int k = (int) std::max<long long> (pos, at);
                if (k > pos) { core.render (L.data() + f0, R.data() + f0, pos, k - pos); pos = k; }
                if (ev[q].type == 0) core.noteOn (ev[q].id, ev[q].note, ev[q].vel); else if (ev[q].type == 2) { P = apply (P, ev[q].p); core.setParams (P); }
                else if (ev[q].type == 4) core.mouthSync (ev[q].vel);
                else if (ev[q].type == 5) core.curLine = (int) ev[q].vel;
                else if (ev[q].type == 6) { lanes = true; for (int k = 0; k < 7; ++k) lm[k] = ev[q].p["m"][(size_t) k].num; gd = ev[q].p["gd"].num; gp = (long long) ev[q].p["gp"].num; }
                else if (ev[q].type == 3) { if (ev[q].p["press"].type == json::Value::Number) core.setPressureExpr (ev[q].p["press"].num); if (ev[q].p["bend"].type == json::Value::Number) core.setBend (ev[q].p["bend"].num); }
                else core.noteOff (ev[q].id); ++q; }
            if (pos < n) { if (core.activeVoices() > 0) core.render (L.data() + f0, R.data() + f0, pos, n - pos); else core.idle (n - pos); }
            if (lanes) core.elGate (L.data() + f0, R.data() + f0, n, lb.data() + 7 * 128);
        }
        std::vector<float> o; o.insert (o.end(), L.begin(), L.end()); o.insert (o.end(), R.begin(), R.end());
        const std::string path = std::string (argv[2]) + "/" + C["name"].str + ".f32";
        std::FILE* fp = std::fopen (path.c_str(), "wb"); std::fwrite (o.data(), 4, o.size(), fp); std::fclose (fp);
    }
    return 0;
}
