// node make_cases_70.js > cases_70.json : RHYTHMS (trials 63, 64, 69) and the ENHANCE bus for the parity check. The rhythm texts are read
// with the page's own parser (RECore.parseRhythm), as the page writes them into elementsLab.
const path = require('path'); const { RECore } = require(path.join(__dirname, '../../tools/elements-dsp.js'));
let seed = 7; const rnd = () => { seed = (seed * 1664525 + 1013904223) >>> 0; return seed / 4294967296; };
const rhy = (text, mode, div) => { const r = RECore.parseRhythm(text, mode || 'beats', div || 2); return { rPos: r.pos, rMs: r.ms, rVel: r.vel, rZone: r.zone, rKind: r.kind, rCycle: r.cycle }; };
const drum = (o) => Object.assign({ inst: 'framedrum', excite: 'strike', force: 0.6, size: 0.55, material: 0.4, decay: 0.5, position: 0.35, level: 0.8, voices: 6, hold: 'auto', bpm: 120, rhythm: 1, rHuman: 0.3 }, o);
const cases = []; const C = (name, params, secs, events) => cases.push({ name: "ry_" + name, params, secs, events });
const key = (on, off, note, vel, id) => [[on, 'on', id || 'k', note || 40, vel || 100], [off, 'off', id || 'k']];
const syncs = (t0, t1, bpm, b0) => { const out = []; for (let b = b0 || 0, t = t0; t < t1; b++, t += 60 / bpm) out.push([t, 'sync', b]); return out; };
// the library, held, at HUMAN 0 and 0.3
RECore.RHYTHMS.forEach(([name, text, mode, div], i) => { const n = name.replace(/[^A-Za-z0-9]+/g, '_');
  C(n, drum(Object.assign({ rHuman: i % 2 ? 0 : 0.3 }, rhy(text, mode, div))), 3.2, key(0.0107, 2.9, 40, 100)); });
// micro ghosts, flams, ruffs, mutes, accents, ms offsets
const TX = [['micro', 'DUM+(ta)>40@20+(ti)>90@12 . (ka)@15 . | dub>20 . (tek)@10 .', 'steps', 4], ['flam_ruff', 'DUM~ ka* TEK_ (dub) | DUM! . ta~ M_', 'beats', 2],
  ['offsets', 'DUM<10 dub>25 . TEK>60@70 | DUM>5 (ti)<30 KA! .', 'steps', 4], ['kit', 'DUM (ti)@14 TEK (ti)@14 | DUM+KA! (ti)@14 TEK (ka)@22', 'steps', 4], ['dense', 'DUM+(ta)>20+(ti)>40+(ta)>60+(ti)>80+(ka)>100 . . .', 'steps', 2]];
TX.forEach(([n, t, m, d]) => C(n, drum(rhy(t, m, d)), 3, key(0.0107, 2.8)));
// GHOST fill
[[0.6, 0.3, 12, 4], [1, 0.5, -20, 3], [0.35, 0.2, 0, 8], [0.8, 0.4, 30, 6]].forEach(([g, l, f, dv], i) => C('ghost' + i, drum(Object.assign({ rGhost: g, rGhLvl: l, rGhFeel: f, rGhDiv: dv }, rhy('DUM . TEK . | DUM DUM TEK .', 'steps', 4))), 3, key(0.0107, 2.8)));
// ACCEL, CALLBACK (the counter moving), TIMER (the session ends with the callback)
C('accel', drum(Object.assign({ rAccel: 0.06 }, rhy('DUM DUM | DUM DUM'))), 5, key(0.0107, 4.8));
C('callback', drum(rhy('DUM ka | DUM ka')), 6.5, key(0.0107, 6.2).concat([[1.5, 'params', { rCall: 1 }]]));
C('callback_release', drum(rhy('DUM ka | DUM ka')), 6, [[0.0107, 'on', 'k', 40, 100], [1.0, 'params', { rCall: 2 }], [2.0, 'off', 'k']]);
C('timer', drum(Object.assign({ rTimer: 0.04 }, rhy('DUM DUM DUM DUM', 'beats', 4))), 7.5, key(0.0107, 7.4));
// locked to the SEQ: syncs every beat (120, 135 BPM), a key pressed mid-bar, two keys (the newest plays), tempo change
C('sync120', drum(rhy('DUM . ka | DUM . ka', 'beats', 3)), 4, syncs(0.0107, 4, 120).concat(key(0.61, 3.7)));
C('sync135', drum(Object.assign({ bpm: 135 }, rhy('DUM ta tek | dum ta tek', 'beats', 3))), 4, syncs(0.0107, 4, 135, 4).concat(key(0.3, 3.5)));
C('twokeys', drum(rhy('DUM dub>20 . .', 'beats', 4)), 4, [[0.0107, 'on', 'a', 40, 100], [1.1, 'on', 'b', 45, 60], [2.2, 'off', 'b'], [3.1, 'off', 'a']]);
C('tempo', drum(rhy('DUM DUM | DUM DUM')), 4, syncs(0.0107, 4, 120).concat(key(0.0107, 3.8), [[2.003, 'params', { bpm: 90 }]]));
C('newtext', drum(rhy('DUM DUM | DUM DUM')), 4, key(0.0107, 3.8).concat([[1.7, 'params', rhy('DUM+(ti)>60 . TEK (ka)@20', 'steps', 4)]]));
// other struck instruments, and the rhythm on a breath / particle instrument (it does not play: a plain note)
[['handpan', 57], ['gong', 45], ['bowl', 60], ['kalimba', 60]].forEach(([inst, note]) => C('inst_' + inst, drum(Object.assign({ inst, hold: 'none' }, rhy('DUM ta | TEK ka', 'beats', 2))), 3, key(0.0107, 2.6, note)));
C('inst_naf', drum(Object.assign({ inst: 'naf', excite: 'blow' }, rhy('DUM DUM'))), 2.5, key(0.0107, 1.8, 69));
C('inst_rainstick', drum(Object.assign({ inst: 'rainstick' }, rhy('DUM DUM'))), 2.5, key(0.0107, 1.8, 60));
// RUN WITH SEQ: the SEQ alone plays it (on NOTE), keys are ignored, it stops 1.25 s after the SEQ; KICK ON CENTRE
C('seq_run', drum(Object.assign({ rSeq: 1, rNote: 40 }, rhy('DUM (ti)@14 TEK (ti)@14 | DUM+KA! (ti)@14 TEK (ka)@22', 'steps', 4))), 5, syncs(0.0107, 3, 120).concat(key(0.8, 1.6, 52, 90, 'x')));
C('seq_note', drum(Object.assign({ rSeq: 1, rNote: 33 }, rhy('DUM DUM | DUM DUM'))), 3, syncs(0.0107, 3, 120).concat([[1.4, 'params', { rNote: 45 }]]));
C('seq_off', drum(Object.assign({ rSeq: 0 }, rhy('DUM DUM | DUM DUM'))), 2, syncs(0.0107, 2, 120));
for (const lc of [0, 1]) for (const low of ['kick', '808', 'sub'])
  C(`lowc${lc}_${low}`, drum(Object.assign({ rSeq: 1, rLowC: lc, low, lowAmt: 0.9, rNote: 40 }, rhy('DUM (ti)@14 TEK (ti)@14 | DUM+KA! (ti)@14 TEK (ka)@22', 'steps', 4))), 3, syncs(0.0107, 3, 120));
C('seq_naf', drum(Object.assign({ inst: 'naf', excite: 'blow', rSeq: 1, rNote: 69 }, rhy('DUM DUM'))), 2.5, syncs(0.0107, 2, 120).concat(key(0.5, 1.2, 72, 90, 'x')));
// the ENHANCE bus on the breath and particle instruments: LOW 808 / KICK / SUB, TAIL up and down
const EQ = (inst, ex, note, o) => ({ inst, excite: ex, force: 0.5, air: 0.45, vibrato: 0.3, level: 0.8, voices: 6, ...o });
const MEL = (n) => [[0.0107, 'on', 'm1', n, 95], [0.7, 'on', 'm2', n + 3, 90], [0.75, 'off', 'm1'], [1.4, 'on', 'm3', n + 5, 92], [1.45, 'off', 'm2'], [2.1, 'off', 'm3']];
for (const [inst, ex, note] of [['naf', 'blow', 69], ['didgeridoo', 'blow', 38], ['fujara', 'blow', 57], ['conch', 'blow', 60], ['droneflute', 'blow', 69], ['tripleflute', 'blow', 69], ['oceandrum', 'strike', 60], ['rainstick', 'rub', 60], ['chimes', 'strike', 72]])
  for (const [n, o] of [['808', { low: '808', lowAmt: 0.8 }], ['kick', { low: 'kick', lowAmt: 0.7, tail: 0.7 }], ['sub', { low: 'sub', lowAmt: 0.9 }], ['tailup', { tail: 0.95 }], ['taildn', { tail: 0.05 }], ['mix', { low: 'sub', lowAmt: 0.5, tail: 0.3 }]])
    cases.push({ name: `eq_${inst}_${n}`, params: EQ(inst, ex, note, o), secs: 3.6, events: MEL(note) });
cases.push({ name: 'eq_tail_moves', params: EQ('naf', 'blow', 69, { tail: 0.9 }), secs: 4, events: MEL(69).concat([[2.3, 'params', { tail: 0.5 }], [3.0, 'on', 'm9', 74, 90], [3.5, 'off', 'm9']]) });
// random rhythms: library texts, ghosts, HUMAN, ACCEL, position, mallets
for (let i = 0; i < 16; i++) {
  const [, text, mode, div] = RECore.RHYTHMS[Math.floor(rnd() * RECore.RHYTHMS.length)];
  C('rnd' + i, drum(Object.assign({ rHuman: rnd(), rGhost: rnd() < 0.5 ? 0 : rnd(), rGhLvl: rnd(), rGhFeel: Math.round(rnd() * 80 - 40), rGhDiv: [2, 3, 4, 6, 8][Math.floor(rnd() * 5)], rAccel: rnd() < 0.3 ? 0.05 : 0,
    position: rnd(), mallet: ['auto', 'felt', 'wood', 'hand'][Math.floor(rnd() * 4)], hide: rnd(), heat: rnd(), low: ['off', 'kick', '808'][Math.floor(rnd() * 3)], lowAmt: rnd(), rLowC: rnd() < 0.5 ? 1 : 0 }, rhy(text, mode, div))),
    3, (rnd() < 0.5 ? syncs(0.0107, 3, 120) : []).concat(key(0.0107 + rnd() * 0.3, 2.8, 36 + Math.floor(rnd() * 12), 40 + Math.floor(rnd() * 87))));
}
cases.forEach((c) => c.events.sort((a, b) => a[0] - b[0]));
process.stdout.write(JSON.stringify(cases));
