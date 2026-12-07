# Resonant Elements parity and host tests

The plugin's Elements engine (`Source/elements/ElementsCore.cpp`) is the page's `elements-dsp.js` (copied to
`tools/elements-dsp.js`) written out in C++ line for line; `ElementsTables.h` is generated from it:

    node tools/elements_tables.js tools/elements-dsp.js Source/elements/ElementsTables.h

1. `python3 make_cases.py > cases.json` : 221 cases (every instrument x the six excites; mallets; chords with voice stealing; every
   control at both extremes; every body control moved on a ringing note; 40 random sets, some with knobs moved while sounding;
   expressive play: every HOLD gesture on every instrument, quick and slow repeats, pressure and bend moving while notes sound)
2. `node render_js.js cases.json js/` (the page's engine) and `render_elements cases.json c/` (the C++), then `python3 compare.py cases.json js c`

    g++ -std=c++17 -O2 -I Source tests/elements/render_elements.cpp Source/elements/ElementsCore.cpp -o render_elements

Result: 155 of 221 bit-identical, worst difference 1.5e-8 (-157 dB; std::pow / exp / cos against V8's, when notes start or knobs move).

`host_test.cpp`: ElementsHost as the processor drives it: silent with no patch, SOLO, BUS to the FX bus or the master,
A+B plays a key once, FOLLOW B ignores layer A, switching off fades then stops, 44.1 kHz, a knob moved on a ringing note (OCTAVE -1
takes it from 523 to 262 Hz), a held strike going on into its HOLD gesture, the mod wheel and aftertouch as pressure, CPU (6 voices: about 1.5-3.5 % of one core).

    g++ -std=c++17 -O2 -I Source tests/elements/host_test.cpp Source/elements/{ElementsHost,ElementsCore}.cpp -o host_test && ./host_test

`plugin_page.py` (copy the built `ui/index.html` beside it as `new53.html`, with `../reopen/fakejuce.js`): the page in plugin mode
sends the C++ the Elements settings in effect: a preset switches it on with its SPACE, Init switches it off, switched on by hand it stays.
