# ORB tests (trials 60-70)

- `node make_cases.js > cases.txt` then `orb_parity cases.txt`: the C++ ORB core (Source/orb/OrbCore.cpp) against the page's
  orb-core.js (tools/orb-core.js), every shape in both motions, jumps, CHAOS, TILT, drawn and wavetable paths, and the gains:
  bit for bit (93 cases, 28086 points). Build: `g++ -std=c++17 -O2 -ffp-contract=off orb_parity.cpp ../../Source/orb/OrbCore.cpp`.
- `mixer_test`: the ORB mixer (Source/orb/OrbMixer.cpp) with four test tones as the engines: reading the settings (LINK, corners),
  a corner alone, equal power, an engine that goes silent handing on its share, MOSAIC replaced, ORB off gliding back and letting
  go, the SEQ's beat. Build: `g++ -std=c++17 -O2 -ffp-contract=off -I../../Source mixer_test.cpp ../../Source/orb/*.cpp`.
- tests/elements/plugin_page.py also checks that ORB ON in the plugin's page sends orb, orbLayers and orbOn to the C++.
- Trial 66 / 67 / 69 (`Source/orb/OrbSacred.cpp`): the eleven SACRED shapes from their constructions (BLOOM in 1/50 steps, BREATHE, PETALS) and
  the QUADRUPLE SPIRAL path, with V8's Math.hypot and Math.atan2 (fdlibm) ported, and the few Math.exp / log / pow values the shapes take written
  out from the page (`node make_sacred_consts.js` regenerates `OrbSacredConst.h`): make_cases.js now has 189 cases (57078 points), all bit for bit.
  The wells' SKIN (spiral4): the gains on the turned point (`wellMap`), checked in mixer_test with the SACRED shapes and the QUADRUPLE SPIRAL moving
  the point. Build orb_parity with `../../Source/orb/OrbSacred.cpp` too.
