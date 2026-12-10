# Resonant Elements parity and host tests

The plugin's Elements engine (`Source/elements/ElementsCore.cpp`) is the page's `elements-dsp.js` (copied to
`tools/elements-dsp.js`) written out in C++ line for line; `ElementsTables.h` is generated from it:

    node tools/elements_tables.js tools/elements-dsp.js Source/elements/ElementsTables.h

1. `python3 make_cases.py > cases.json` : 221 cases (every instrument x the six excites; mallets; chords with voice stealing; every
   control at both extremes; every body control moved on a ringing note; 40 random sets, some with knobs moved while sounding;
   expressive play: every HOLD gesture on every instrument, quick and slow repeats, pressure and bend moving while notes sound)
2. `node render_js.js cases.json js/` (the page's engine) and `render_elements cases.json c/` (the C++), then `python3 compare.py cases.json js c`

    g++ -std=c++17 -O2 -I Source tests/elements/render_elements.cpp Source/elements/ElementsCore.cpp -o render_elements

Result: 154 of 229 bit-identical, worst difference 6e-8 (-144 dB; std::pow / exp / cos against V8's, when notes start or knobs move).

`host_test.cpp`: ElementsHost as the processor drives it: silent with no patch, SOLO, BUS to the FX bus or the master,
A+B plays a key once, FOLLOW B ignores layer A, switching off fades then stops, 44.1 kHz, a knob moved on a ringing note (OCTAVE -1
takes it from 523 to 262 Hz), a held strike going on into its HOLD gesture, the mod wheel and aftertouch as pressure, CPU (6 voices: about 1.5-3.5 % of one core).

    g++ -std=c++17 -O2 -I Source tests/elements/host_test.cpp Source/elements/{ElementsHost,ElementsCore}.cpp -o host_test && ./host_test

`plugin_page.py` (copy the built `ui/index.html` beside it as `new53.html`, with `../reopen/fakejuce.js`): the page in plugin mode
sends the C++ the Elements settings in effect: a preset switches it on with its SPACE, Init switches it off, switched on by hand it stays.

## Breath & Air (trial 57)
Two cores in `ElementsBreath.cpp` (the page's BA block line for line): **air** (Native American flute, fujara, shakuhachi) and
**lip** (didgeridoo, conch). The struck cores are untouched: `Core::noteOn / noteOff / tune / renderVoice / alloc / panic` only
branch to the breath code for a breath instrument or voice. `ElementsTables.h` now carries each breath instrument's `Breath` spec.
Only + - * / sqrt floor and the page's own sine, exp and atan are used, and CMakeLists turns FMA contraction off for the Elements
sources (clang contracts by default on arm64), so the breath cores match the page bit for bit:

    python3 make_cases_breath.py > cases_breath.json   # 91 cases: every gesture, overblowing up and down, snap and bends, slurs, chords, 30 random sets, struck <-> breath
    g++ -std=c++17 -O2 -ffp-contract=off -I Source tests/elements/render_elements.cpp Source/elements/{ElementsCore,ElementsBreath}.cpp -o render_elements

Result: 91 of 91 bit-identical. The 229 earlier cases are unchanged (154 bit-identical, worst -144 dB; the C++ renders of them are
byte-for-byte what they were before this change). `host_test.cpp` adds: a blown note holds while the key is down and stops after;
CC2 breath (host MIDI CC2 -> `ElementsHost::breath`; pressure is the largest of wheel, aftertouch and CC2); every breath
instrument at 44.1 kHz; CPU about 0.4 % of one core per breath voice. `plugin_page.py` adds two breath presets reaching the C++.

## Rhythmic mouth (trial 58)
`ElementsBreath.cpp` `Core::mouthControl` mirrors the page's BM block; `Core::idle` keeps the clock running through silence (the host
calls it when nothing sounds, as the worklet does); the host turns the page's SEQ `Clock` anchor and each step's `Gate` time into
sample-accurate beat syncs (`ElementsHost::seqClock / seqStep`, tempo from the state's bpm). Parity: `make_cases_breath.py` now has
105 cases (14 for the mouth: every pattern, syncs, tempo and LEN changes, silence between notes): 105 bit-identical. Host test: the
SEQ clock moves the pattern; MOUTH off ignores it.
