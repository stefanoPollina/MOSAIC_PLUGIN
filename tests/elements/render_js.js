// node render_js.js cases.json outdir : the same cases through the page's engine (tools/elements-dsp.js)
const fs = require('fs'), path = require('path'); const { RECore } = require(path.join(__dirname, '../../tools/elements-dsp.js'));
const cases = JSON.parse(fs.readFileSync(process.argv[2])); const out = process.argv[3]; const SR = 48000;
for (const C of cases) {
  const c = new RECore(SR, 0x5eed1234); c.setParams(C.params); const N = Math.round(C.secs * SR), L = new Float32Array(N), R = new Float32Array(N);
  const q = C.events.map((e) => [Math.round(e[0] * SR)].concat(e.slice(1)));
  for (let f0 = 0; f0 < N; f0 += 128) { let pos = 0; const n = Math.min(128, N - f0); const Ls = L.subarray(f0), Rs = R.subarray(f0);
    while (q.length) { const at = q[0][0] - f0; if (at >= n) break; const k = Math.max(pos, at); if (k > pos) { c.render(Ls, Rs, pos, k - pos); pos = k; }
      const e = q.shift(); if (e[1] === 'on') c.noteOn(e[2], e[3], e[4]); else if (e[1] === 'params') c.setParams(Object.assign({}, c.p, e[2])); else if (e[1] === 'expr') c.setExpr(e[2]); else if (e[1] === 'sync') c.mouthSync(e[2]); else c.noteOff(e[2]); }
    if (pos < n) { if (c.activeVoices() > 0) c.render(Ls, Rs, pos, n - pos); else if (c.idle) c.idle(n - pos); } }
  const o = new Float32Array(N * 2); o.set(L); o.set(R, N); fs.writeFileSync(path.join(out, C.name + '.f32'), Buffer.from(o.buffer));
}
