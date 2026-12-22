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

## Breath phrases (trial 59)

`ElementsBreath.cpp`'s `mouthControl` follows elements-dsp.js's BM block line for line. The host reads the phrase arrays the
page wrote into elementsLab (mPos mDur mCode mVel mGl mVox mBend mCycle, human); the C++ has no parser. `phrase_cases.js`
reads 14 phrases with the page's parser for `make_cases_breath.py` (on all five instruments, with syncs, tempo changes and
HUMANIZE 0 / 0.4 / 1): 106/106 breath cases bit-identical.

## Drums & voicing (trial 61)
`ElementsVoicing.cpp` is the page's DV blocks line for line. It covers:
- **BRIGHT** (trial 60's voicing)
- **CONDITIONS:** heat, damp, hide, fur, back
- **The re-voiced skin:** Bessel strike weights, the open back, the cross-brace / lacing / rattles, the mallet resting on a ringing skin, the stroke from velocity, the uneven hide's pairs, pressure re-tuning
- **ENHANCE:** LOW 808 / kick / sub / bass, skin, presence, warmth, tail
- **The drone flutes:** a melody pipe plus 1 or 2 drone pipes, each its own instrument (`<flute>~d0`, `~d1` in `ElementsTables.h`)

The small edits in `ElementsCore.cpp` follow the page's inline DV blocks. `tools/elements_tables.js` now writes each instrument's drone count.

    python3 make_cases_61.py > cases_61.json   # 72 cases: every condition, hide, back, stroke, ENHANCE on struck instruments, both drone flutes, 20 random sets
    g++ -std=c++17 -O2 -ffp-contract=off -I Source tests/elements/render_elements.cpp Source/elements/{ElementsCore,ElementsBreath,ElementsVoicing}.cpp -o render_elements

Results:
- **Trial 61's cases:** 71 of 72 bit-identical, worst −151 dB (a BODY filter's std::cos against V8's).
- **The 229 struck cases:** 155 bit-identical, worst −144 dB, as before.
- **The 106 breath and phrase cases:** all bit-identical.
- **Against the previous plugin build:**
  - every instrument but the frame drum renders byte for byte as before (203 / 229, and 106 / 106);
  - the frame drum with `bright` renders byte for byte as before (26 / 26).

`host_test.cpp` adds three checks:
- CONDITIONS and ENHANCE reach the engine from the patch.
- One key on the triple drone flute plays three pipes, and letting go ends all three.
- CPU for the re-voiced drum with rattles, sub and ENHANCE, 6 voices rolling: about 1.5 % of one core.

The host's MIDI pressure now goes through `setPressureExpr`, as the page's expr message does, so a re-voiced skin re-tunes under pressure.

## Rhythms (trials 63, 64, 69) and the ENHANCE bus (trial 64)
`ElementsRhythm.cpp` is the page's RY, GS, EQ and Q9 blocks line for line, each wrapper its own method in the page's chain
(noteOn: RUN WITH SEQ -> ENHANCE bus -> RHYTHM -> the instrument; ryStrike: KICK ON CENTRE -> fingertip -> stroke). It covers:
- **RHYTHM:** a held key plays the read rhythm (rPos rMs rVel rZone rKind rCycle from elementsLab: the C++ has no parser), locked to the
  SEQ's beat through the same syncs as the breath phrases (the host now syncs when MOUTH or RHYTHM is on); HUMAN, ACCEL, TIMER, CALLBACK
- **Micro ghosts and GHOST:** fingertip strokes to the ms (+-1 s), the GHOST fill of the free grid slots (different every cycle)
- **The ENHANCE bus:** LOW 808 / KICK / SUB and TAIL up / down for the breath and particle instruments
- **RUN WITH SEQ** (the SEQ alone plays the rhythm on NOTE; keys ignored; stops 1.25 s after the SEQ) and **KICK ON CENTRE**

    node make_cases_70.js > cases_70.json   # 119 cases: the whole library at two HUMANs, micro ghosts, flams, ruffs, mutes, ms offsets, GHOST, ACCEL,
                                            # CALLBACK, TIMER, SEQ-locked at 120 / 135, two keys, tempo and text changes, other instruments, RUN WITH SEQ,
                                            # KICK ON CENTRE x LOW, the ENHANCE bus on 9 instruments x 6 settings, 16 random sets
    g++ -std=c++17 -O2 -ffp-contract=off -I Source tests/elements/render_elements.cpp Source/elements/{ElementsCore,ElementsBreath,ElementsVoicing,ElementsRhythm}.cpp -o render_elements

Result: 119 cases, 98 bit-identical, worst difference 3e-8 (-151 dB: std::pow / exp / log against V8's, as before). The earlier suites against the
trial-70 page: 229 cases 155 bit-identical (-144 dB), breath 106/106, trial 61 71/72 (-151 dB); the C++ renders of all of them are byte-for-byte
the trial-61 build's except `dv_enh_oceandrum` (the ocean drum with LOW 808: a bus instrument, now with the bus, as the page).
`host_test.cpp` adds: a held key plays the rhythm on and on; RUN WITH SEQ plays from the SEQ's step gates alone and stops with the SEQ (another
part's key ignored); off, the gates play nothing; KICK ON CENTRE changes the kit; LOW SUB from the patch on a breath instrument.
`plugin_page.py` adds: the read rhythm, RUN WITH SEQ, KICK ON CENTRE and GHOST reach the C++; the ORB's SACRED shape, BLOOM, BREATHE, PETALS,
SKIN and the QUADRUPLE SPIRAL reach the C++.

## Trials 83-89: lip fixes, the HUMAN groove, THE CHAMBER, LANES + PULSE GATE + DUO, the MACROS
`ElementsBreath.cpp` now carries the page's E1, G4, W1, C2, EL, PL and D4 blocks line for line. The page's baControl chain is one method each,
in the page's order: MACROS -> LANES -> the core with its mouth -> TRACT -> the CHAMBER controls -> TONGUE ON THE PHRASE. `tools/elements-dsp.js`
is the trial-110 engine (the tables did not change). The renderers take two more events: `[t, 'line', 0|1]` (DUO's layer) and
`[t, 'lanes', { m: [7 lane values], gd, gp }]` (the 7 lanes held, the gate lane a square of depth gd and period gp samples), fed per 128-sample
quantum as the page's worklet does (elIn at the top, elGate on the whole quantum).

    python3 make_cases_110.py > cases_110.json   # 117 cases: TRACT on five vowels and eight phrases, every CHAMBER control on and off the tube, tongue
                                                # and cheek on phrases, close breaths, every lane on every control, the PULSE GATE (depth, FEEL, MOUTH,
                                                # PULSE), DUO on three instruments, the four MACROS, 24 random sets
    g++ -std=c++17 -O2 -ffp-contract=off -I Source tests/elements/render_elements.cpp Source/elements/{ElementsCore,ElementsBreath,ElementsVoicing,ElementsRhythm}.cpp -o render_elements

Results against the trial-110 page engine:
- **Trials 83-89:** 117 of 117 bit-identical (every feature checked to change the sound).
- **The earlier suites:** breath and phrases 106 / 106, trial 61 71 / 72, rhythms 98 / 119, struck 155 / 229, worst -144 dB, all as before.

The host takes the voice's lanes 4-10 and the gate (`setLanes`, every quantum, as the page connects the synth's output 2 always) and posts DUO's
line before each note. `host_test.cpp` adds: TRACT and GLOTTIS from the patch change the didgeridoo; the gate lane opens and shuts Resonant;
DUO plays two lines from layers A and B. Not ported: the SPACE macro, which reshapes the page's room (rsWet, rsEcho), and the room itself is
not in the plugin yet.
