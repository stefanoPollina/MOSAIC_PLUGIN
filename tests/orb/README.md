# ORB tests (trial 60)

- `node make_cases.js > cases.txt` then `orb_parity cases.txt`: the C++ ORB core (Source/orb/OrbCore.cpp) against the page's
  orb-core.js (tools/orb-core.js), every shape in both motions, jumps, CHAOS, TILT, drawn and wavetable paths, and the gains:
  bit for bit (93 cases, 28086 points). Build: `g++ -std=c++17 -O2 -ffp-contract=off orb_parity.cpp ../../Source/orb/OrbCore.cpp`.
- `mixer_test`: the ORB mixer (Source/orb/OrbMixer.cpp) with four test tones as the engines: reading the settings (LINK, corners),
  a corner alone, equal power, an engine that goes silent handing on its share, MOSAIC replaced, ORB off gliding back and letting
  go, the SEQ's beat. Build: `g++ -std=c++17 -O2 -ffp-contract=off -I../../Source mixer_test.cpp ../../Source/orb/*.cpp`.
- tests/elements/plugin_page.py also checks that ORB ON in the plugin's page sends orb, orbLayers and orbOn to the C++.
