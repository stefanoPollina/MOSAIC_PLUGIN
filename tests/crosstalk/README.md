# CROSSTALK parity (trials 106, 109)

`Source/dsp/Crosstalk.cpp` is the page's `mosaic-crosstalk` worklet line for line: SOUND (a peak follower in dB against the threshold through
RESPONSE), PATTERN (an LFO lane's value), STEPS (the SEQ's steps at the time each plays, or an LFO lane's step marks), STEP SHAPE and DEPTH
FOLLOW / SET, LENGTH, DYNAMICS (duck / gate / swell, hold, knee, sync, mix, DUCK SHAPE) and the lookahead delay on a target. The curve maths
(`ctI`: straight, smooth Catmull-Rom, stepped) is the page's.

    python3 make_cases.py /tmp/ctt                    # 25 cases: sound, pattern, steps from the SEQ and from a lane, DYNAMICS, 12 random sets
    node render_js.js path/to/golive-trial-110.html /tmp/ctt   # the page's worklet class, run offline (its PROC, from the page)
    g++ -std=c++17 -O2 -ffp-contract=off -I Source tests/crosstalk/render_ct.cpp Source/dsp/{Crosstalk,MosaicState}.cpp -o render_ct && ./render_ct /tmp/ctt
    python3 compare.py /tmp/ctt

Result: 25 cases, the gains within 6e-8 of the page's (one or two float steps from std::exp / log10 / pow against V8's), every case moving.

The voice now runs a slot's LFO lane into channels 12-15 as the page's synth worklet does (output 3: the pattern value, or the step mark
1 + depth on the sample a step starts, and the step number). `tests/t110/compare_lanes.py` with `STATES=tests/t110/ct_states.json`: 3 of 3
bit-identical (channels 12-15 live), and the earlier lane states 4 of 4.

In the plugin: when a slot is on, the engines render on their own (as for ORB), CROSSTALK hears them where the page taps them (Formula and
Resonant: bus or dry, whichever they use), applies the gains (and the lookahead) and then ORB or the plain sum mixes them. The page's SEQ sends
each step to the plugin (`ctstep`, patched into `MosaicCT.seqStep` by `tools/build_ui.py`), and the meter goes back with the voices meter.
When no slot is on, the old path runs unchanged.
