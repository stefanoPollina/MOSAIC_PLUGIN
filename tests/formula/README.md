# Formula parity tests

The plugin's Formula engine (`Source/formula/FormulaGen.cpp`) is the page's own Formula processor, converted to C++ by
`tools/js2cpp.js` and run on `Source/formula/jsrt` (the language's value rules) and `FormulaExpr.cpp` (the maths expressions the page compiles with `new Function`).

1. `python3 tools/capture_formula_worklet.py ui/mosaic.html /tmp/formula_worklet.js` (the module the page builds for its AudioWorklet)
2. `node tools/js2cpp.js /tmp/formula_worklet.js Source/formula/FormulaGen.cpp`
3. Cases: messages exactly as the page posts them (rack, audition, bpm, wave, inversion, mix, psyPat, psySeed, dry, note, reset) at sample frames.
   `chrome_render.py cases.json outdir` renders them through the page's real processor (offline, 48 kHz);
   `render_formula cases.json outdir` through the C++; `compare.py cases.json js_dir c_dir` compares.

Results at trial 52: all 1,059 sounds (one slot each, Performance) and 300 randomised racks (1-4 slots in every mode, all auditions,
waves, mix modes, time modes, directions, inversion, dry, psy pattern lock, note changes and resets) are bit-identical to Chrome.

## host_test.cpp

FormulaHost end to end, from the presets' own `formulaLab` (`host_labs.txt`, one per line): silent with no patch, BLEND/SOLO,
follow A/B, BUS on (FX bus) and off (master), root keys, voice stealing, panic, switching off, a sample-rate change, CPU per voice.

    g++ -std=c++17 -O2 -I Source tests/formula/host_test.cpp Source/formula/{jsrt,FormulaExpr,FormulaGen,FormulaHost}.cpp -o host_test
    ./host_test tests/formula/host_labs.txt
