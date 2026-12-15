// ORB core (trial 60): where the point is and how much of each engine it plays. A line-for-line port of the page's
// formula-lab/orb/orb-core.js (same operations in the same order, own sine / exp / log, doubles, compiled with
// -ffp-contract=off), so a path at a given beat lands on the same spot in the page and the plugin.
// Corners: 0 top left, 1 top right, 2 bottom left, 3 bottom right (y = 0 at the top). No allocation after construction.
#pragma once
#include <array>
#include <cstdint>

namespace mosaic::orb
{
constexpr int NSHAPES = 35, CHAOS = 19, DRAWN = 20, WAVE = 21, OSC = 22, SACRED0 = 23, QUAD = 34;   // trial 66: 23..33 the SACRED shapes; trial 69: 34 the QUADRUPLE SPIRAL
constexpr int MAXP = 64, MAXW = 256, ATT_N = 256, TAB = 512, ATT_SETTLE = 32;

struct Osc { int wave = 0; double ratio = 2, index = 0, pd = 0, fold = 0, xmod = 0, sub = 0, phase = 0.25; };

// what a patch's state.orb carries (made safe as the page's sane() does), plus each corner's engine
struct Settings
{
    bool on = false, orbit = false; double x = 0.5, y = 0.5; int shape = 0, dir = 0, div = 3, motion = 0, step = 2;
    double size = 1, rot = 0, tilt = 0, chaos = 0, glide = 0.3, focus = 0.5;
    int dn = 0; std::array<double, 2 * MAXP> draw {};
    int wn = 0; std::array<double, 3 * MAXW> path {};
    Osc osc;
    std::array<char, 4> corners { 'm', 'w', 'f', 'e' };
    double bloom = 0.5, breathe = 0; int petals = 0;   // trial 66: the SACRED shapes' BLOOM, BREATHE, PETALS
    bool spiral4 = false;   // trial 67: SKIN 'spiral4' (the wells): the blend on the turned point
};

double sin (double x);
double cos (double x);
double exp (double x);
double log (double x);
double hash (int i, int salt);
double noise (double s, int salt);
extern const double DIVS[7];
extern const double STEPS[4];

class Orbit
{
public:
    Orbit();
    void reset();
    void setDraw (const Settings& o);
    void setPath (const Settings& o);
    // where the point is at this beat (beats only go forward, apart from jumps, which the attractors handle)
    const double* at (const Settings& o, double beat);
private:
    void along (const double* P, int n, double p, bool closed);
    void shape (int k, double p);
    void sacred (const Settings& o, int k, double p, double ph);   // trial 66 / 69 (OrbSacred.cpp)
    void osc (const Osc& q, double t);
    void attStep (int k);
    void attStart (int k);
    void attPos (int k);
    void attAt (int k, long long target);
    void raw (const Settings& o, double beat);
    const double* place (const Settings& o, double ox, double oy, double oz);
    std::array<double, MAXP> dx {}, dy {}; int dn = 0;
    std::array<double, 3 * MAXW> w {}; int wn = 0;
    double ox = 0, oy = 0, oz = 0, out[2] { 0.5, 0.5 }, a[3] {}, b[3] {};
    double s0 = 1, s1 = 1, s2 = 1; long long done = 0; int shapeWas = -1; long long stepWas = -2; int stepShape = -1;
    double px0 = 0, py0 = 0, pz0 = 0, px1 = 0, py1 = 0, pz1 = 0;
    struct Sacred; Sacred* sc = nullptr;   // the SACRED tables: the last one built (made in the constructor; built again only when the figure, BLOOM step or PETALS change)
public:
    ~Orbit();
    Orbit (const Orbit&) = delete; Orbit& operator= (const Orbit&) = delete;
};

// the gains for the four corners at the point (FOCUS sharpens; equal power over the corners whose engine is on)
void gains (double x, double y, const bool active[4], double g[4], double focus);
// trial 67: the wells (SKIN spiral4): the pad turned 45 degrees, NORTH -> top left, EAST -> top right, WEST -> bottom left, SOUTH -> bottom right
void wellMap (double x, double y, double out[2]);
}
