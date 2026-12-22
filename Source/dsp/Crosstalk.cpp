#include "Crosstalk.h"
#include <algorithm>
#include <cmath>

namespace mosaic
{
namespace
{
// one curve maths for the drawing and the sound (the page's ctI): straight / smooth (Catmull-Rom) / stepped
double ctI (const std::vector<double>& a, double x, int m)
{
    const int n = (int) a.size(); if (n < 2) return n ? a[0] : 0;
    x = x < 0 ? 0 : x > 1 ? 1 : x; const double f = x * (n - 1); const int j = (int) std::floor (f); if (j >= n - 1) return a[(size_t) n - 1]; const double u = f - j;
    if (m == 2) return a[(size_t) j]; if (m != 1) return a[(size_t) j] + (a[(size_t) j + 1] - a[(size_t) j]) * u;
    const double p0 = a[(size_t) (j > 0 ? j - 1 : 0)], p1 = a[(size_t) j], p2 = a[(size_t) j + 1], p3 = a[(size_t) (j + 2 < n ? j + 2 : n - 1)], u2 = u * u, u3 = u2 * u;
    const double v = 0.5 * (2 * p1 + (-p0 + p2) * u + (2 * p0 - 5 * p1 + 4 * p2 - p3) * u2 + (-p0 + 3 * p1 - 3 * p2 + p3) * u3); return v < 0 ? 0 : v > 1 ? 1 : v;
}
}

void Crosstalk::prepare (double sampleRate)
{
    sr = sampleRate; q.reserve (64);
    for (auto& d : dl) { const size_t L = (size_t) std::ceil (0.05 * sr) + 4; for (auto& c : d.c) c.assign (L, 0.f); d.w = 0; d.d = 0; d.target = 0; }
}

void Crosstalk::set (const CtConf& c, double b)
{
    conf = c; bpm = b > 0 ? b : 120;
    const double look = conf.dyn.on ? std::max (0.0, std::min (40.0, conf.dyn.look)) / 1000 : 0;
    for (int e = 0; e < 4; ++e)
    {
        bool use = false;
        if (look > 0) for (int k = 0; k < 2; ++k) { const auto& s = conf.s[(size_t) k]; if (s.on && s.tgt == e && (conf.dyn.follow == 3 || conf.dyn.follow == k + 1)) use = true; }
        dl[e].target = use ? look : 0;
    }
}

void Crosstalk::seqStep (int index, double time, double dur, bool on, double vel)
{
    if (q.size() >= 64) q.erase (q.begin());
    q.push_back ({ index, time, dur, vel, on });
    std::stable_sort (q.begin(), q.end(), [] (const Ev& a, const Ev& b) { return a.t < b.t; });
}

void Crosstalk::fire (int k, double depth, double dur, int index, double now)
{
    const auto& s = conf.s[(size_t) k];
    if (s.depthSet && index >= 0 && ! s.depths.empty()) { const double v = s.depths[(size_t) (index % (int) s.depths.size())]; depth = v == v && v != 0 ? v : 0; }
    if (! (depth > 0)) return;
    if (! (dur > 0)) dur = lastT[k] >= 0 && now - lastT[k] > 0.01 && now - lastT[k] < 4 ? now - lastT[k] : 60 / bpm / 4;
    lastT[k] = now; stT[k] = 0; stD[k] = std::max (0.005, dur * std::max (0.25, std::min (8.0, conf.s[(size_t) k].slen))); stA[k] = std::min (1.0, depth); trig[k] = 1; if (index >= 0) idx[k] = index;
}

void Crosstalk::process (const float* const in[4][2], const float* const* lanes, int n, double t0)
{
    if (! active()) { for (auto& a : g) std::fill (a.begin(), a.begin() + n, 1.f); q.clear(); return; }
    const auto& Dy = conf.dyn; const bool dOn = Dy.on;
    auto co = [this] (double ms) { return 1 - std::exp (-1 / (std::max (0.05, ms) * 0.001 * sr)); };
    const double pa = co (1), pr = co (30), ac1 = co (0.7);
    struct Pk { bool on, seq, fd; int by, si, ti; double a, ac, rc, thr; bool heard; };
    Pk P[2];
    for (int k = 0; k < 2; ++k)
    {
        const auto& s = conf.s[(size_t) k];
        P[k] = { s.on, s.by == 2 && ! s.stepLane, dOn && (Dy.follow == 3 || Dy.follow == k + 1), s.by, s.src, s.tgt,
                 std::max (-1.0, std::min (1.0, s.amt)), co (s.att), co (s.rel), std::min (-1.0, s.thr), s.heard };
    }
    const double win = std::max (0.01, Dy.sync * 60 / bpm);
    const double range = std::max (-60.0, std::min (0.0, Dy.range)); const int mode = Dy.mode; const double mix = std::max (0.0, std::min (1.0, Dy.mix));
    const double dA = co (Dy.att), dR = co (Dy.rel), holdS = std::max (0.0, Dy.hold) * 0.001 * sr;
    const double knee = std::max (0.0, std::min (24.0, Dy.knee)), hOn = 0.02 + knee / 120, hOff = hOn * 0.5;
    size_t qh = 0; while (qh < q.size() && q[qh].t < t0 - 0.05) ++qh;   // missed steps (late messages) are dropped, not played late
    for (int i = 0; i < n; ++i)
    {
        const double now = t0 + i / sr;
        while (qh < q.size() && q[qh].t <= now) { const Ev e = q[qh++]; if (e.on) for (int k = 0; k < 2; ++k) if (P[k].on && P[k].seq) fire (k, e.v, e.dur, e.i, now); }
        double gg[4] { 1, 1, 1, 1 };
        for (int k = 0; k < 2; ++k)
        {
            const auto& s = P[k]; const auto& c = conf.s[(size_t) k]; if (! s.on || s.ti < 0) continue;
            double x = 0, gk = 1;
            if (s.by == 2)
            {
                if (! s.seq) { const double v = lanes && lanes[k] ? lanes[k][i] : 0; if (v >= 1) { const float* ic = lanes ? lanes[2 + k] : nullptr; fire (k, v - 1, 0, ic ? (int) std::floor (ic[i] + 0.5) : -1, now); } }
                const double tt = stT[k], D = stD[k]; x = tt < D ? ctI (c.stepShape, tt / D, c.stepMode) * stA[k] : (c.stepShape.empty() ? 0 : c.stepShape.back() * stA[k]);
                stT[k] = tt + 1 / sr;
            }
            else if (s.by == 1) { const double v = lanes && lanes[k] ? lanes[k][i] : 0; const double tn = std::max (0.0, std::min (0.98, (s.thr + 60) / 60)); x = (v - tn) / (1 - tn); }
            else
            {
                double a = 0; if (s.si >= 0 && in[s.si][0]) { const double l = std::abs (in[s.si][0][i]), r = in[s.si][1] ? std::abs (in[s.si][1][i]) : l; a = l > r ? l : r; }
                const double p = pk[k]; pk[k] = a > p ? p + (a - p) * pa : p + (a - p) * pr;
                const double db = 20 * std::log10 (pk[k] + 1e-9), span = std::max (6.0, -s.thr); x = (db - s.thr) / span;
            }
            x = x < 0 ? 0 : x > 1 ? 1 : x;
            if (s.fd)
            {
                int hit = 0;
                if (s.by == 2) hit = trig[k]; else { if (arm[k] && x > hOn) { hit = 1; arm[k] = 0; } else if (x < hOff) arm[k] = 1; }
                if (hit) ht[k] = 0;
                const double t = ht[k] / win; ht[k] += 1 / sr;
                const double gs = t < 1 ? ctI (Dy.shape, t, Dy.shapeMode) : (Dy.shape.empty() ? 1 : Dy.shape.back());
                const double e = 1 - std::max (0.0, std::min (1.0, gs));
                const double tg = mode == 1 ? std::pow (10, range * (1 - e) / 20) : mode == 2 ? std::pow (10, std::min (6.0, -range) * e / 20) : std::pow (10, range * e / 20);
                const double cc = cur[k];
                if (tg < cc) { cur[k] = cc + (tg - cc) * dA; hc[k] = holdS; } else if (hc[k] > 0) hc[k]--; else cur[k] = cc + (tg - cc) * dR;
                gk = 1 + mix * (cur[k] - 1);
            }
            else
            {
                const double yr = s.by == 2 ? x : ctI (c.curve, x, c.curveMode);
                const double yy = y[k]; const bool up = yr > yy;
                y[k] = yy + (yr - yy) * (s.by == 2 ? (up ? std::max (s.ac, ac1) : s.rc > ac1 ? s.rc : std::max (s.rc, 0.002)) : (up ? s.ac : s.rc));
                gk = s.a < 0 ? 1 + s.a * y[k] : (1 - s.a) + s.a * y[k];
            }
            trig[k] = 0;
            gg[s.ti] *= gk;
            if (! s.heard && s.by == 0 && s.si >= 0) gg[s.si] = 0;
            if (x > mk[k]) mk[k] = x; if (gk < mr[k]) mr[k] = gk;
        }
        for (int e = 0; e < 4; ++e) g[(size_t) e][(size_t) i] = 1.0f + (float) (gg[e] - 1);   // the worklet writes gain - 1 (float), the GainNode adds it to 1
    }
    q.erase (q.begin(), q.begin() + (long) qh);
    if (++mb >= 8) { mb = 0; for (int k = 0; k < 2; ++k) { mtr.k[k] = mk[k]; mtr.r[k] = mr[k]; mtr.i[k] = idx[k]; mk[k] = 0; mr[k] = 1; } mtr.fresh = true; }
}

void Crosstalk::apply (int e, float* L, float* R, float* L2, float* R2, int n)
{
    auto& d = dl[e]; const auto& G = g[(size_t) e]; const int len = (int) d.c[0].size(); float* io[4] { L, R, L2, R2 };
    const double k = 1 - std::exp (-1 / (0.02 * sr));
    const bool delayOn = d.target > 0 || d.d > 1e-7;
    for (int i = 0; i < n; ++i)
    {
        double ds = 0; int a = 0, b = 0; double fr = 0;
        if (delayOn) { d.d += (d.target - d.d) * k; ds = d.d * sr; const int di = (int) std::floor (ds); fr = ds - di; a = ((d.w - di) % len + len) % len; b = ((d.w - di - 1) % len + len) % len; }
        for (int c = 0; c < 4; ++c)
        {
            float x = io[c] ? io[c][i] : 0.f; auto& line = d.c[c];
            line[(size_t) d.w] = x;   // the delay line always listens (as the page's DelayNode)
            if (delayOn) x = (float) (line[(size_t) a] + (line[(size_t) b] - line[(size_t) a]) * fr);
            if (io[c]) io[c][i] = x * G[(size_t) i];
        }
        d.w = (d.w + 1) % len;
    }
    if (! delayOn) d.d = 0;
}
} // namespace mosaic
