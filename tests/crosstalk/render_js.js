// node render_js.js core.html dir : each case through the page's mosaic-crosstalk worklet (trial 109), gains - 1 for the 4 engines (float32)
const fs = require('fs'), path = require('path');
const html = fs.readFileSync(process.argv[2], 'utf8'), dir = process.argv[3];
const i0 = html.indexOf('<script id="crosstalk-core-109">'), i1 = html.indexOf('</script>', i0);
const window = {}; new Function('window', 'document', html.slice(i0 + html.slice(i0).indexOf('>') + 1, i1))(window, {});
const PROC = window.MosaicCT.proc, cases = JSON.parse(fs.readFileSync(path.join(dir, 'cases.json'))); const SR = 48000;
for (const C of cases) {
  let Cls = null; const G = { sampleRate: SR, currentTime: 0 };
  class AudioWorkletProcessor { constructor() { this.port = { postMessage() {}, onmessage: null }; } }
  new Function('AudioWorkletProcessor', 'registerProcessor', 'G', 'with (G) {' + PROC + '}')(AudioWorkletProcessor, (n, c) => { Cls = c; }, G);
  const p = new Cls(); const N = Math.round(C.secs * SR);
  const buf = new Float32Array(fs.readFileSync(path.join(dir, C.name + '.in.f32')).buffer.slice(0)), ch = (c) => buf.subarray(c * N, (c + 1) * N);
  p.port.onmessage({ data: { type: 'p', x: window.MosaicCT.sane(C.x), bpm: C.bpm } });
  const out = new Float32Array(4 * N), seq = C.seq.slice(); let si = 0;
  for (let f0 = 0; f0 < N; f0 += 128) {
    const n = Math.min(128, N - f0); G.currentTime = f0 / SR;
    while (si < seq.length && seq[si][1] < (f0 + 128) / SR + 0.1) { const e = seq[si++]; p.port.onmessage({ data: { type: 'st', i: e[0], t: e[1], dur: e[2] == null ? undefined : e[2], on: e[3], v: e[4] } }); }
    const inputs = [0, 1, 2, 3].map((k) => [ch(2 * k).slice(f0, f0 + n), ch(2 * k + 1).slice(f0, f0 + n)]);
    inputs.push([8, 9, 10, 11].map((c) => ch(c).slice(f0, f0 + n)));
    const outs = [0, 1, 2, 3].map(() => [new Float32Array(n)]);
    p.process(inputs, outs);
    for (let k = 0; k < 4; k++) out.set(outs[k][0], k * N + f0);
  }
  fs.writeFileSync(path.join(dir, C.name + '.js.f32'), Buffer.from(out.buffer));
}
