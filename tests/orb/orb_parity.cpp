// orb_parity cases.txt : the plugin's ORB core against the page's, bit for bit
#include "../../Source/orb/OrbCore.h"
#include <cmath>
#include <cstdio>
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
using namespace mosaic::orb;
int main (int argc, char** argv)
{
    std::ifstream in (argc > 1 ? argv[1] : "cases.txt"); std::string line; int cases = 0, bad = 0, pts = 0, gbad = 0, gn = 0; double worst = 0; Settings S; Orbit* R = nullptr; int caseNo = 0; bool reported = false;
    while (std::getline (in, line))
    {
        std::istringstream ss (line); std::string tag;
        if (line.rfind ("CASE ", 0) == 0)
        {
            ss >> tag; std::vector<double> v; double d; while (ss >> d) v.push_back (d);
            size_t i = 0; S = Settings(); S.on = true; S.bloom = v[i++]; S.breathe = v[i++]; S.petals = (int) v[i++]; S.orbit = v[i++] != 0; S.shape = (int) v[i++]; S.dir = (int) v[i++]; S.div = (int) v[i++]; S.motion = (int) v[i++]; S.step = (int) v[i++];
            S.size = v[i++]; S.rot = v[i++]; S.tilt = v[i++]; S.chaos = v[i++]; S.glide = v[i++]; S.focus = v[i++]; S.x = v[i++]; S.y = v[i++];
            S.osc.wave = (int) v[i++]; S.osc.ratio = v[i++]; S.osc.index = v[i++]; S.osc.pd = v[i++]; S.osc.fold = v[i++]; S.osc.xmod = v[i++]; S.osc.sub = v[i++]; S.osc.phase = v[i++];
            S.dn = (int) v[i++]; for (int k = 0; k < 2 * S.dn; ++k) S.draw[(size_t) k] = v[i++];
            S.wn = (int) v[i++]; for (int k = 0; k < 3 * S.wn; ++k) S.path[(size_t) k] = v[i++];
            delete R; R = new Orbit(); R->setDraw (S); R->setPath (S); ++cases; ++caseNo; reported = false;
        }
        else if (line == "END") {}
        else if (line.rfind ("GAINS ", 0) == 0)
        {
            ss >> tag; double v[13]; for (double& d : v) ss >> d; bool act[4]; for (int k = 0; k < 4; ++k) act[k] = v[2 + k] != 0; double g[4]; gains (v[0], v[1], act, g, v[6]);
            ++gn; for (int k = 0; k < 4; ++k) if (std::memcmp (&g[k], &v[7 + k], 8) != 0) { ++gbad; std::printf ("gains %g %g differ at %d: %.17g vs %.17g\n", v[0], v[1], k, g[k], v[7 + k]); break; }
        }
        else
        {
            double b, x, y; ss >> b >> x >> y; const double* p = R->at (S, b); ++pts; { const double dd = std::max (std::abs (p[0] - x), std::abs (p[1] - y)); if (dd > worst) worst = dd; }
            if (std::memcmp (&p[0], &x, 8) != 0 || std::memcmp (&p[1], &y, 8) != 0) { ++bad; if (! reported) { reported = true; std::printf ("case %d (shape %d motion %d dir %d) differs at beat %.6g: %.17g %.17g vs %.17g %.17g\n", caseNo, S.shape, S.motion, S.dir, b, p[0], p[1], x, y); } }
        }
    }
    std::printf ("%d cases, %d points, %d differ (worst %.3g); gains %d, %d differ\n", cases, pts, bad, worst, gn, gbad);
    return bad || gbad;
}
