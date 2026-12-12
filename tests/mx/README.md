# MOD matrix bridge tests (trials 55-56)

The cross-engine matrix routes: WT SCAN, envelope times, performance macros (trial 55); Resonant Elements' knobs, TABLE's
macros, filter and level, and EL LEVEL as a source (trial 56).

- **Voice parity** (envelope routes change the sound sample by sample): `STATES=tests/mx/voice_states.json python3 tests/compare_voice.py`
  against the trial-56 worklet (serve its `WORKLET_SOURCE` as `mosaic-voice.js`). Result: 6/6 bit-identical.
- `table_mx.cpp`: WT SCAN sums move TABLE's scan (crossfading cached frames); the WT SCAN source reads scan + offset.
  `g++ -std=c++17 -O2 -I Source tests/mx/table_mx.cpp Source/dsp/{TableEngine,WtCore,PeriodicOsc}.cpp -o table_mx && ./table_mx`
- `elements_mod.cpp`: matrix offsets on Elements give exactly the sound of the same knobs moved (0 difference).
  `g++ -std=c++17 -O2 -I Source tests/mx/elements_mod.cpp Source/elements/{ElementsHost,ElementsCore}.cpp -o elements_mod && ./elements_mod`
- `plugin_page.py`: the plugin page (ui/index.html, fake JUCE backend) takes the C++ sums ('mx' events) and moves TABLE CUTOFF and the
  macros around their knobs, returns to the knobs when the routes go, and sends the C++ none of the browser bridge's messages.
