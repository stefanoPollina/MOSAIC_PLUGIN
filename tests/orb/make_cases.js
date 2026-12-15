// node make_cases.js > cases.txt : the page's ORB core at many beats, for orb_parity.cpp (17 significant digits round-trip exactly)
const O = require('../../tools/orb-core.js'); const out = []; const f = (v) => (+v).toPrecision(17);
const wave = O.wavePath((m) => { const a = new Float32Array(256); for (let i = 0; i < 256; i++) a[i] = Math.sin(2 * Math.PI * i / 256) * (1 - m) + (i < 128 ? 1 : -1) * m; return a; });
const sets = [];
for (let k = 0; k < O.SHAPES.length; k++) for (const v of [{}, { motion: 1, step: 1, glide: 0.5 }, { dir: 2, size: 0.7, rot: 33, tilt: 40, chaos: 0.3, div: 5, x: 0.3, y: 0.6 }, { dir: 1, motion: 1, step: 3, glide: 0, div: 6 }])
  sets.push(Object.assign({ orbit: true, shape: k, draw: k === O.DRAWN ? [-1, -1, 1, -1, 0.2, 1, -0.5, 0.3] : [], path: k === O.WAVE ? wave : [],
    osc: k === O.OSC ? { wave: (v.dir || 0) + (v.motion ? 1 : 0), ratio: 2.5, index: 3, pd: 0.4, fold: 0.3, xmod: 0.5, sub: 0.2, phase: 0.1 } : undefined }, v));
sets.push({ orbit: false, x: 0.2, y: 0.9 });
// trial 66 / 69: the SACRED shapes at other BLOOMs, PETALS and with BREATHE (a new table each 1/50 of BLOOM), and the QUADRUPLE SPIRAL
for (let k = 23; k <= 34; k++) for (const v of [{ bloom: 0.1 }, { bloom: 0.93, petals: 8 }, { breathe: 0.8, bloom: 0.4, petals: 3 }, { breathe: 1, bloom: 0.5, motion: 1, step: 0, glide: 0.4, petals: 5 }])
  sets.push(Object.assign({ orbit: true, shape: k, div: 2 }, v));
for (const s0 of sets) {
  const s = O.sane(s0), R = new O.Orbit(); R.setDraw(s.draw); R.setPath(s.path);
  const q = s.osc, hdr = [s.bloom, s.breathe, s.petals, s.orbit ? 1 : 0, s.shape, s.dir, s.div, s.motion, s.step, s.size, s.rot, s.tilt, s.chaos, s.glide, s.focus, s.x, s.y, q.wave, q.ratio, q.index, q.pd, q.fold, q.xmod, q.sub, q.phase, s.draw.length / 2, ...s.draw, s.path.length / 3, ...s.path].map(f);
  const beats = []; let b = 0; for (let i = 0; i < 300; i++) { b += i % 50 === 49 ? 3.7 : 0.0371 + (i % 7) * 0.01; beats.push(b); } beats.push(1.5, 40);   // forward, some jumps, one back
  out.push('CASE ' + hdr.join(' '));
  for (const bt of beats) { const p = R.at(s, bt); out.push(f(bt) + ' ' + f(p[0]) + ' ' + f(p[1])); }
  out.push('END');
}
// gains
for (const [x, y, act, foc] of [[0.5, 0.5, [1, 1, 1, 1], 0.5], [0.13, 0.77, [1, 1, 1, 1], 0], [0.9, 0.2, [1, 0, 1, 1], 1], [0.3, 0.3, [0, 0, 0, 1], 0.7], [1, 0, [0, 1, 1, 1], 0.4]]) {
  const g = new Float64Array(4); O.gains(x, y, act, g, foc); out.push('GAINS ' + [x, y, ...act, foc, ...g].map(f).join(' '));
}
console.log(out.join('\n'));
