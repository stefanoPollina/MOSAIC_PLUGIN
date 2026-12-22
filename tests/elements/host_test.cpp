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
// the page's elementsLab, with some keys changed (",\"key\":value" pairs replace the defaults, or are added: no duplicate keys)
static std::string lab (const char* extra)
{
    std::vector<std::pair<std::string, std::string>> kv = { { "on", "true" }, { "follow", "\"AB\"" }, { "mode", "\"solo\"" }, { "bus", "true" }, { "voices", "6" }, { "level", "0.8" },
        { "inst", "\"bowl\"" }, { "excite", "\"strike\"" }, { "mallet", "\"auto\"" }, { "force", "0.5" }, { "rate", "0.5" }, { "octave", "0" },
        { "size", "0.5" }, { "material", "0.6" }, { "decay", "0.5" }, { "position", "0.5" }, { "damp", "0" }, { "beat", "0.5" }, { "water", "0" }, { "hold", "\"auto\"" }, { "repeat", "true" }, { "choke", "-1" },
        { "air", "0.5" }, { "overblow", "0.5" }, { "vibrato", "0.2" }, { "vowel", "0.35" }, { "growl", "0" }, { "snap", "false" }, { "tonic", "-1" }, { "mouth", "false" }, { "human", "0" }, { "mCycle", "1" }, { "mPos", "[0,0.5]" }, { "mDur", "[0.5,0.5]" }, { "mCode", "[1,0]" }, { "mVel", "[0.85,0.85]" }, { "mGl", "[0.006,0.045]" }, { "mVox", "[-99,-99]" }, { "mBend", "[0,0]" } };
    std::string e = extra; size_t i = 0;
    while ((i = e.find ("\"", i)) != std::string::npos)
    {
        const size_t k2 = e.find ("\"", i + 1), colon = e.find (':', k2), end = e.find (",\"", colon);
        const std::string key = e.substr (i + 1, k2 - i - 1), val = e.substr (colon + 1, end == std::string::npos ? std::string::npos : end - colon - 1);
        bool found = false; for (auto& p : kv) if (p.first == key) { p.second = val; found = true; }
        if (! found) kv.push_back ({ key, val });   // a key the defaults don't list (trial 61's): added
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
    // a knob moved while a note rings (SEQ automation sends a new state): the ringing note follows (OCTAVE -1 halves its pitch)
    {
        ElementsHost k; k.prepare (sr); k.setPatch (lab (",\"decay\":0.9")); long long fk = 0; float a[128] {}, b[128] {}, c[128] {}, d2[128] {};
        k.process (a, b, c, d2, fk); fk += 128; k.noteOn (9, 48, 100, 0, fk / sr);
        // energy at a frequency over the next `quanta` blocks (Goertzel)
        auto at = [&] (int quanta, double f1, double f2, double& e1, double& e2) { double c1 = 2 * std::cos (2 * 3.141592653589793 * f1 / sr), c2 = 2 * std::cos (2 * 3.141592653589793 * f2 / sr), a1 = 0, b1 = 0, a2 = 0, b2 = 0;
            for (int q = 0; q < quanta; ++q) { float x[128] {}, y[128] {}, u[128] {}, w[128] {}; k.process (x, y, u, w, fk); fk += 128;
                for (int i = 0; i < 128; ++i) { double t = x[i] + c1 * a1 - b1; b1 = a1; a1 = t; t = x[i] + c2 * a2 - b2; b2 = a2; a2 = t; } }
            e1 = a1 * a1 + b1 * b1 - c1 * a1 * b1; e2 = a2 * a2 + b2 * b2 - c2 * a2 * b2; };
        double hi1, lo1, hi2, lo2; at (40, 523.25, 261.63, hi1, lo1); at (375, 523.25, 261.63, hi1, lo1);
        k.setPatch (lab (",\"decay\":0.9,\"octave\":-1")); at (40, 523.25, 261.63, hi2, lo2); at (375, 523.25, 261.63, hi2, lo2);
        check (hi1 > lo1 * 100 && lo2 > hi2 * 100, "a knob moved on a ringing note (OCTAVE -1): the note itself drops from 523 to 262 Hz");
        std::printf ("info  before: 523 Hz %.3g, 262 Hz %.3g; after: 523 Hz %.3g, 262 Hz %.3g\n", hi1, lo1, hi2, lo2);
    {   // expressive play through the host: a held bowl strike turns into a rub (HOLD auto, not none); the mod wheel and aftertouch press harder; bend moves POSITION
        auto tail = [&] (const char* extra, double wheel, double touch) {
            ElementsHost x; x.prepare (sr); x.setPatch (lab (extra)); long long fx = 0;
            if (wheel > 0) x.modWheel (wheel, 0.0); if (touch > 0) x.aftertouch (touch, 0.0);
            play (x, sr, 2.5, fx, { { 0.05, 48 } }); return play (x, sr, 1, fx).bus; };
        const double none = tail (",\"hold\":\"none\"", 0, 0), autoRub = tail ("", 0, 0);
        check (autoRub > none * 1.2, "HOLD auto: a held bowl strike goes on into a rub (louder tail than HOLD none)");
        const double rub0 = tail (",\"excite\":\"rub\",\"hold\":\"none\"", 0, 0), rubW = tail (",\"excite\":\"rub\",\"hold\":\"none\"", 1, 0), rubT = tail (",\"excite\":\"rub\",\"hold\":\"none\"", 0, 1);
        check (rubW > rub0 * 1.2 && std::abs (rubW - rubT) < 1e-9, "mod wheel or aftertouch at full: a rub presses harder (the larger of the two counts)");
        {   // CHOKE: the counter in the patch going up silences what rings
            ElementsHost x; x.prepare (sr); x.setPatch (lab (",\"choke\":1")); long long fx = 0; play (x, sr, 0.5, fx, { { 0.05, 48 } });
            x.setPatch (lab (",\"choke\":2")); play (x, sr, 0.3, fx); const double after = play (x, sr, 0.3, fx).bus;
            ElementsHost y; y.prepare (sr); y.setPatch (lab (",\"choke\":1")); long long fy = 0; play (y, sr, 0.5, fy, { { 0.05, 48 } }); play (y, sr, 0.3, fy); const double ring = play (y, sr, 0.3, fy).bus;
            std::printf ("info  choke: after %.5f ring %.5f\n", after, ring); check (after < ring * 0.01, "CHOKE: the counter going up fades everything out");
        }
        std::printf ("info  tail peaks: strike %.3f, strike->rub %.3f; rub %.3f, wheel %.3f, aftertouch %.3f\n", none, autoRub, rub0, rubW, rubT);
    }
    }
    {   // BREATH & AIR (trial 57) through the host: a blown note holds while the key is down and stops after; CC2 is breath; every breath instrument speaks
        auto held = [&] (const char* extra, double cc2, double wheel, double rate) {
            ElementsHost x; x.prepare (rate); x.setPatch (lab (extra)); long long fx = 0; float a[128] {}, b[128] {}, c[128] {}, d2[128] {}; x.process (a, b, c, d2, fx); fx += 128;
            if (cc2 > 0) x.breath (cc2, fx / rate); if (wheel > 0) x.modWheel (wheel, fx / rate);
            x.noteOn (5, 60, 100, 0, fx / rate); x.noteOn (6, 60, 100, 1, fx / rate);
            play (x, rate, 0.5, fx); const double during = play (x, rate, 1.0, fx).bus;
            x.noteOff (5, fx / rate); x.noteOff (6, fx / rate); play (x, rate, 3.0, fx); const double after = play (x, rate, 0.3, fx).bus;
            return std::array<double, 3> { during, after, (double) x.activeVoices() }; };
        const auto naf = held (",\"inst\":\"naf\",\"excite\":\"blow\"", 0, 0, 48000);
        check (naf[0] > 0.05 && naf[1] == 0 && naf[2] == 0, "Native American flute: sounds while held, silent and no voices after release");
        const auto quiet = held (",\"inst\":\"naf\",\"excite\":\"blow\",\"force\":0", 0, 0, 48000), cc = held (",\"inst\":\"naf\",\"excite\":\"blow\",\"force\":0", 0.9, 0, 48000), wh = held (",\"inst\":\"naf\",\"excite\":\"blow\",\"force\":0", 0, 0.9, 48000);
        check (cc[0] > quiet[0] * 1.5 && std::abs (cc[0] - wh[0]) < 1e-9, "CC2 blows harder (as much as the mod wheel at the same value)");
        std::printf ("info  breath: force 0 %.3f, CC2 0.9 %.3f, wheel 0.9 %.3f\n", quiet[0], cc[0], wh[0]);
        for (const char* ins : { "fujara\",\"excite\":\"cascade", "shakuhachi\",\"excite\":\"sigh", "didgeridoo\",\"excite\":\"pulse", "conch\",\"excite\":\"swell" })
        {
            std::string e = std::string (",\"inst\":\"") + ins + "\""; const auto r1 = held (e.c_str(), 0, 0, 44100);
            std::printf ("info  %s at 44.1 kHz: %.3f\n", e.c_str(), r1[0]); check (r1[0] > 0.02 && r1[2] == 0, "a breath instrument speaks at 44.1 kHz and ends");
        }
        {   // CPU: one breath voice for 10 s of audio
            for (const char* ins : { "naf", "didgeridoo" })
            {
                std::string e = std::string (",\"inst\":\"") + ins + "\",\"excite\":\"blow\"";
                ElementsHost x; x.prepare (48000); x.setPatch (lab (e.c_str())); long long fx = 0; play (x, 48000, 0.01, fx); x.noteOn (5, 48, 100, 0, fx / 48000.0);
                const auto t0 = std::chrono::steady_clock::now(); play (x, 48000, 10, fx);
                const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
                std::printf ("info  CPU %s (one voice, sounding %d): %.2f %% of one core\n", ins, x.activeVoices(), secs / 10 * 100);
            }
        }
    }
    {   // the breath phrase (trial 59) through the host: the SEQ's clock (Clock anchor + step gates) moves the pattern; MOUTH off ignores it
        auto run = [&] (const char* extra, double anchor) {
            ElementsHost x; x.prepare (48000); x.setPatch (lab (extra)); x.setTempo (120); long long fx = 0; play (x, 48000, 0.01, fx);
            x.noteOn (5, 36, 100, 0, fx / 48000.0); if (anchor > 0) x.seqClock (anchor);
            std::vector<float> out; for (int q = 0; q < 48000 * 3 / 128; ++q) { float a[128] {}, b[128] {}, c[128] {}, d2[128] {};
                if (anchor > 0) for (double g = anchor; g < 3; g += 0.125) if (g >= fx / 48000.0 && g < (fx + 128) / 48000.0) x.seqStep (g);   // 16th-note gates
                x.process (a, b, c, d2, fx); fx += 128; out.insert (out.end(), a, a + 128); }
            return out; };
        const char* stops = ",\"inst\":\"didgeridoo\",\"excite\":\"blow\",\"mouth\":true";   // the phrase 'Tuh .' twice a beat (the lab defaults)
        const auto free1 = run (stops, -1), seqA = run (stops, 0.31), seqB = run (stops, 0.31 + 0.125);
        check (free1 != seqA && seqA != seqB, "PHRASE: the SEQ's clock moves the phrase (a later anchor shifts it)");
        const char* off = ",\"inst\":\"didgeridoo\",\"excite\":\"blow\",\"mouth\":false";
        check (run (off, -1) == run (off, 0.31), "PHRASE off: the SEQ's clock changes nothing");
    }
    {   // DRUMS & VOICING (trial 61) through the host: the patch's CONDITIONS / ENHANCE / drone keys reach the engine
        auto peak = [&] (const char* extra, int note, double secs, double hold) {
            ElementsHost x; x.prepare (48000); x.setPatch (lab (extra)); long long fx = 0; play (x, 48000, 0.01, fx); x.noteOn (5, note, 110, 0, fx / 48000.0);
            double pk = 0; for (int q = 0; q < (int) (48000 * secs / 128); ++q) { float a[128] {}, b[128] {}, c[128] {}, d2[128] {}; if (q == (int) (48000 * hold / 128)) x.noteOff (5, fx / 48000.0);
                x.process (a, b, c, d2, fx); fx += 128; for (int i = 0; i < 128; ++i) pk = std::max (pk, (double) std::abs (a[i])); }
            return std::make_pair (pk, x.activeVoices()); };
        const auto plain = peak (",\"inst\":\"framedrum\",\"hold\":\"none\"", 40, 1, 0.1), soaked = peak (",\"inst\":\"framedrum\",\"hold\":\"none\",\"wet\":1", 40, 1, 0.1);
        const auto boom = peak (",\"inst\":\"framedrum\",\"hold\":\"none\",\"low\":\"808\",\"lowAmt\":0.9", 40, 1, 0.1);
        std::printf ("info  frame drum peak: as voiced %.3f, soaked %.3f, + 808 %.3f\n", plain.first, soaked.first, boom.first);
        check (soaked.first < plain.first * 0.9 && boom.first > plain.first * 1.1, "CONDITIONS and ENHANCE from the patch reach the engine (DAMP soaked is quieter, LOW 808 is bigger)");
        ElementsHost x; x.prepare (48000); x.setPatch (lab (",\"inst\":\"tripleflute\",\"excite\":\"blow\",\"drone1\":\"oct\",\"drone2\":\"fifth\"")); long long fx = 0; play (x, 48000, 0.01, fx);
        x.noteOn (5, 69, 100, 0, fx / 48000.0); play (x, 48000, 0.5, fx); const int sounding = x.activeVoices();
        x.noteOff (5, fx / 48000.0); play (x, 48000, 2, fx);
        check (sounding == 3 && x.activeVoices() == 0, "TRIPLE DRONE FLUTE: one key plays the melody pipe and two drone pipes; letting go ends all three");
        {   // CPU: the re-voiced drum with everything on, six voices rolling
            ElementsHost y; y.prepare (48000); y.setPatch (lab (",\"inst\":\"framedrum\",\"excite\":\"roll\",\"back\":\"rattle\",\"low\":\"sub\",\"skin\":0.7,\"presence\":0.6,\"warmth\":0.5")); long long fy = 0; play (y, 48000, 0.01, fy);
            for (int k = 0; k < 6; ++k) y.noteOn ((uint32_t) (10 + k), 36 + 2 * k, 100, 0, fy / 48000.0);
            const auto t0 = std::chrono::steady_clock::now(); play (y, 48000, 10, fy);
            const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            std::printf ("info  CPU re-voiced frame drum, rattles + sub + ENHANCE, %d voices rolling: %.2f %% of one core\n", y.activeVoices(), secs / 10 * 100);
            check (secs / 10 < 0.06, "the re-voiced drum with everything on stays light (under 6 % of one core)");
        }
    }
    {   // RHYTHMS (trials 63, 64, 69) through the host: a held key plays the rhythm; RUN WITH SEQ plays it from the SEQ's step gates alone
        // (keys ignored) and stops when the SEQ stops; KICK ON CENTRE keeps LOW under the DUMs only
        const std::string KIT = ",\"inst\":\"framedrum\",\"hold\":\"auto\",\"rhythm\":true,\"rPos\":[0,0.25,0.5,0.75,1,1,1.25,1.5,1.75],\"rMs\":[0,0,0,0,0,0,0,0,0],\"rVel\":[1,0.14,1,0.14,1,1.15,0.14,1,0.22],\"rZone\":[0.04,0.75,0.96,0.75,0.04,0.9,0.75,0.96,0.9],\"rKind\":[0,2,0,2,0,0,2,0,2],\"rCycle\":2";
        auto run = [&] (const std::string& extra, bool key, double seqUntil, double secs, std::vector<float>* keep = nullptr, bool other = true) {
            ElementsHost x; x.prepare (48000); x.setPatch (lab (extra.c_str())); x.setTempo (120); long long fx = 0; play (x, 48000, 0.01, fx);
            if (key) x.noteOn (5, 40, 100, 0, fx / 48000.0);
            if (seqUntil > 0) x.seqClock (0.0107);
            std::vector<double> rms; double acc = 0; int cnt = 0;
            for (int q = 0; q < (int) (48000 * secs / 128); ++q) { float a[128] {}, b[128] {}, c[128] {}, d2[128] {};
                for (double g = 0.0107; g < seqUntil; g += 0.125) if (g >= fx / 48000.0 && g < (fx + 128) / 48000.0) x.seqStep (g);
                if (q == 100 && other) x.noteOn (9, 52, 90, 0, fx / 48000.0);   // another part's key, 0.27 s in
                x.process (a, b, c, d2, fx); fx += 128; for (int i = 0; i < 128; ++i) { acc += (double) a[i] * a[i]; if (keep) keep->push_back (a[i]); } if (++cnt == 94) { rms.push_back (std::sqrt (acc / (94 * 128))); acc = 0; cnt = 0; } }
            return rms; };   // RMS per 0.25 s
        auto mean = [] (const std::vector<double>& v, size_t a, size_t b) { double s = 0; for (size_t i = a; i < b && i < v.size(); ++i) s += v[i]; return s / (double) (b - a); };
        const auto held = run (KIT, true, -1, 3);
        int hits = 0; for (size_t i = 1; i < held.size(); ++i) hits += held[i] > 0.01;
        check (hits >= 10, "RHYTHM: a held key plays the rhythm on and on (every quarter second sounds)");
        const auto seq = run (KIT + ",\"rSeq\":true,\"rNote\":40", false, 2.0, 4.5);
        std::printf ("info  RUN WITH SEQ: playing %.4f, 1.5 s after the SEQ stops %.4f\n", mean (seq, 2, 7), mean (seq, 14, 18));
        check (mean (seq, 2, 7) > 0.02 && mean (seq, 14, 18) < mean (seq, 2, 7) * 0.05, "RUN WITH SEQ: the SEQ alone plays the rhythm, and it stops when the SEQ stops");
        const auto off = run (KIT, false, 2.0, 2.5, nullptr, false);
        check (mean (off, 0, 9) < 1e-4, "RUN WITH SEQ off: the SEQ's gates alone play nothing");
        std::vector<float> lc0, lc1; run (KIT + ",\"rSeq\":true,\"low\":\"kick\",\"lowAmt\":0.9", false, 2.0, 2.0, &lc0); run (KIT + ",\"rSeq\":true,\"rLowC\":true,\"low\":\"kick\",\"lowAmt\":0.9", false, 2.0, 2.0, &lc1);
        double d = 0; for (size_t i = 0; i < lc0.size(); ++i) d = std::max (d, (double) std::abs (lc0[i] - lc1[i]));
        check (d > 0.01, "KICK ON CENTRE changes the kit (LOW only under the centre strokes)");
        // the ENHANCE bus on a breath instrument: LOW SUB adds the octave under
        auto flute = [&] (const char* e) { ElementsHost x; x.prepare (48000); x.setPatch (lab (e)); long long fx = 0; play (x, 48000, 0.01, fx); x.noteOn (5, 69, 100, 0, fx / 48000.0); return play (x, 48000, 1.0, fx).bus; };
        const double plain = flute (",\"inst\":\"naf\",\"excite\":\"blow\""), sub = flute (",\"inst\":\"naf\",\"excite\":\"blow\",\"low\":\"sub\",\"lowAmt\":1");
        std::printf ("info  naf: plain %.4f, with LOW SUB %.4f\n", plain, sub);
        check (sub > plain * 1.05, "ENHANCE on a breath instrument: LOW SUB from the patch adds to it");
    }
    {   // trials 85-88: the CHAMBER from the patch, the voice's lanes and PULSE GATE through setLanes, DUO's two lines from layers A and B
        auto didj = [&] (const char* e, int gate, std::vector<std::pair<int, int>> keys) {
            ElementsHost x; x.prepare (48000); x.setPatch (lab (e)); long long fx = 0; play (x, 48000, 0.01, fx);
            for (auto [n, ly] : keys) x.noteOn ((uint32_t) (n * 10 + ly), n, 100, ly, fx / 48000.0);
            static float ln[8][128]; const float* lp[8]; for (int c = 0; c < 8; ++c) lp[c] = ln[c];
            std::vector<float> out; for (int q = 0; q < 375; ++q) { float a[128] {}, b[128] {}, c[128] {}, d2[128] {};
                for (int i = 0; i < 128; ++i) { for (int c = 0; c < 7; ++c) ln[c][i] = 0; ln[7][i] = gate && ((fx + i) % 9600) >= 4800 ? -1.0f : 0.0f; }
                x.setLanes (lp); x.process (a, b, c, d2, fx); fx += 128; for (int i = 0; i < 128; ++i) out.push_back (a[i]); }
            return out; };
        auto rms = [] (const std::vector<float>& v, size_t a, size_t b) { double s = 0; for (size_t i = a; i < b; ++i) s += (double) v[i] * v[i]; return std::sqrt (s / (double) (b - a)); };
        const char* D = ",\"inst\":\"didgeridoo\",\"excite\":\"blow\"";
        const auto plain = didj (D, 0, { { 36, 0 } }), tract = didj ((std::string (D) + ",\"tract\":true,\"glottis\":0.9").c_str(), 0, { { 36, 0 } });
        double d = 0; for (size_t i = 0; i < plain.size(); ++i) d = std::max (d, (double) std::abs (plain[i] - tract[i]));
        check (d > 0.05, "TRACT and GLOTTIS from the patch change the didgeridoo");
        const auto gated = didj (D, 1, { { 36, 0 } });
        double open = 0, shut = 1e9; for (size_t w = 24000; w + 2000 < 33600; w += 400) { const double r = rms (gated, w, w + 2000); open = std::max (open, r); shut = std::min (shut, r); }   // over one gate period
        std::printf ("info  PULSE GATE: open %.4f shut %.5f\n", open, shut);
        check (open > 0.02 && shut < open * 0.05, "PULSE GATE: the voice's gate lane (setLanes) opens and shuts Resonant");
        const auto one = didj (",\"inst\":\"naf\",\"excite\":\"blow\",\"duo\":false", 0, { { 60, 0 }, { 67, 1 } }), two = didj (",\"inst\":\"naf\",\"excite\":\"blow\",\"duo\":true", 0, { { 60, 0 }, { 67, 1 } });
        std::printf ("info  DUO: one line %.4f, two lines %.4f\n", rms (one, 24000, 48000), rms (two, 24000, 48000));
        check (rms (two, 24000, 48000) > rms (one, 24000, 48000) * 1.2, "DUO: layers A and B play two lines (one line without it)");
    }
    std::printf ("%s\n", fails ? "SOME CHECKS FAILED" : "all checks pass"); return fails ? 1 : 0;
}
