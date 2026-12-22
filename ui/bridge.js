/* Mosaic VST3 bridge. Runs before Mosaic's own scripts when the page is inside the plugin.
   Mosaic keeps doing everything it does in a browser (presets, banks, sequencer, BANK, automation, the TABLE editor),
   but its sound is made by the plugin: the Engine below sends Mosaic's audio messages to the C++ engines and shows
   the plugin's clock, meters and output in place of Web Audio's. */
(function () {
  'use strict';
  const J = window.__JUCE__ && window.__JUCE__.backend;
  if (!J) return;                                   // an ordinary browser: Mosaic runs as it always has
  const MP = window.MosaicPlugin = { active: true };

  /* ---------- Mosaic FX (the separate effect plugin): only the FX bus is shown and used ---------- */
  let FXO = false, fresh = false, lfoDefaults = () => null;
  try {
    const init = window.__JUCE__.initialisationData || {};
    FXO = !!(init.mosaicFxOnly && init.mosaicFxOnly[0]);
    fresh = FXO && !(init.mosaicState && init.mosaicState[0] && init.mosaicState[0].length > 2) && !localStorage.getItem('continuum-mosaic-last-state-v2');
  } catch (e) { /* not the FX plugin */ }
  MP.fxOnly = FXO;
  // the browser's AUDIO buffer menu does nothing in a plugin (the DAW sets the buffer): hide it
  { const st = document.createElement('style'); st.textContent = '#audioBufWrap{display:none!important}'; (document.head || document.documentElement).appendChild(st); }
  if (FXO) {
    // MOSAIC LFOs are the FX Suite's own: the page rebuilds its settings from the controls it knows when it starts, so the bridge
    // keeps them (from the project, or from a state the DAW has just restored) and adds them to everything it sends and saves
    try {
      const fromRestore = sessionStorage.getItem('mosaicfx-lfo'); sessionStorage.removeItem('mosaicfx-lfo');
      const init = window.__JUCE__.initialisationData || {}, saved = init.mosaicState && init.mosaicState[0];
      const l = fromRestore ? JSON.parse(fromRestore) : saved && saved.length > 2 ? (JSON.parse(saved).fx || {}).lfo : null;
      if (Array.isArray(l) && l.length === 3) MP.lfoCfg = l;
    } catch (e) { /* defaults */ }
    document.documentElement.classList.add('mosaic-fx-only');
    const css = document.createElement('style');
    css.textContent = 'html.mosaic-fx-only nav.tabs>button:not([data-page="fx"]),html.mosaic-fx-only #layerChip,html.mosaic-fx-only .layer-edit,' +
      'html.mosaic-fx-only .presets,html.mosaic-fx-only .master-knob,html.mosaic-fx-only .voicebox,html.mosaic-fx-only footer.bed,html.mosaic-fx-only #mp-follow{display:none!important}' +
      'html.mosaic-fx-only .plugin{grid-template-rows:58px 34px minmax(0,1fr)!important}' +
      // nothing shows until the FX page is up, so the synth's pages never flash first
      'html.mosaic-fx-only{background:#0b0c0e}html.mosaic-fx-only:not(.fx-ready) body{visibility:hidden!important}';
    (document.head || document.documentElement).appendChild(css);
    const toFx = () => {
      const tab = document.querySelector('nav.tabs>button[data-page="fx"]'), brand = document.querySelector('.brand em');
      if (!tab) { setTimeout(toFx, 100); return; }
      if (brand && brand.textContent.trim() === 'MOSAIC') brand.textContent = 'MOSAIC FX SUITE';
      if (fresh) {   // a new Mosaic FX on a track: every effect off, so the audio passes clean until something is switched on
        fresh = false;
        try { const st = window.MosaicBank && window.MosaicBank.getState(); if (st && st.fx) { st.fx.reverbWet = 0; if (MP.engine) MP.engine.setState(st); } } catch (e) { console.error(e); }
      }
      if (!tab.classList.contains('on')) tab.click();
      try { lfoCard(); xyNote(); } catch (e) { console.error(e); }
      // the synth's SIGNAL note (voices, oscillators, layers) does not describe an effect plugin
      try { document.querySelectorAll('.page-fx section.panel > h3').forEach((h) => { if (h.textContent.trim() === 'SIGNAL') h.parentElement.style.display = 'none'; }); } catch (e) { /* layout only */ }
      requestAnimationFrame(() => requestAnimationFrame(reveal));
    };
    /* ---- MOSAIC LFOs: three tempo-synced LFOs (or 16-step patterns) that move FX controls; the plugin runs them on the DAW's beat ---- */
    const LFO_DESTS = [['busFilter', 'FILTER (bus DJ filter)'], ['djLpf', 'DJ ISOLATOR low-pass'], ['djHpf', 'DJ ISOLATOR high-pass'], ['phaserWet', 'PHASER mix'], ['chorusMix', 'CHORUS mix'],
      ['ensMix', 'ENSEMBLE mix'], ['tremDepth', 'TREMOLO depth'], ['fsShift', 'PSY FREQ SHIFT shift'], ['fsMix', 'PSY FREQ SHIFT mix'], ['rotSpeed', 'VINTAGE ROTARY speed'], ['rotMix', 'VINTAGE ROTARY mix'],
      ['vowPos', 'VOWEL MORPH position'], ['apDepth', 'STEREO AUTO-PAN depth'], ['bpMix', 'BARBERPOLE mix'], ['rtMix', 'WARM RING TREM mix'], ['delayWet', 'DELAY mix'], ['delayFb', 'DELAY feedback'],
      ['ppMix', 'PING-PONG mix'], ['dubMix', 'DUB SPACE ECHO mix'], ['dubFb', 'DUB SPACE ECHO regen'], ['reverbWet', 'REVERB mix'], ['springMix', 'SPRING TANK mix'], ['gcMix', 'GRANULAR CLOUD mix'],
      ['width', 'WIDTH'], ['tapeWow', 'ANALOG TAPE wow'], ['tlAngle', 'MASTER TILT angle']];
    const LFO_RATES = [[0.25, '1/16'], [0.5, '1/8'], [0.75, '1/8 dot'], [1, '1/4'], [2, '1/2'], [4, '1 BAR'], [8, '2 BARS'], [16, '4 BARS'], [32, '8 BARS']];
    const LFO_SHAPES = [['sine', 'SINE'], ['tri', 'TRIANGLE'], ['saw', 'SAW UP'], ['ramp', 'SAW DOWN'], ['square', 'SQUARE'], ['random', 'RANDOM'], ['steps', 'STEPS (16)']];
    lfoDefaults = () => [
      { on: false, dest: 'busFilter', div: 4, shape: 'sine', depth: -0.5, steps: [1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0] },
      { on: false, dest: 'reverbWet', div: 0.25, shape: 'steps', depth: 0.5, steps: [0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 1, 1] },
      { on: false, dest: 'dubMix', div: 1, shape: 'random', depth: 0.5, steps: [1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0] }];
    const lfoState = () => {
      const st = window.MosaicBank && window.MosaicBank.getState(); if (!st || !st.fx) return null;
      if (!MP.lfoCfg) MP.lfoCfg = lfoDefaults(); st.fx.lfo = MP.lfoCfg;
      return st;
    };
    const lfoSend = () => { const st = lfoState(); if (st && MP.engine) MP.engine.setState(st); };
    const lfoCard = () => {
      if (document.querySelector('.mfx-lfo')) return;
      const motion = [...document.querySelectorAll('.fx-group')].find((g) => g.textContent.trim() === 'MOTION'); if (!motion || !lfoState()) return;
      const css = document.createElement('style');
      css.textContent = '.mfx-lfo .mfx-lane{display:grid;grid-template-columns:auto minmax(0,1.6fr) minmax(0,.9fr) minmax(0,1fr) minmax(0,1.3fr);gap:8px;align-items:center;margin:0 0 8px}' +
        '.mfx-lfo .mfx-lane .switch{min-width:46px}.mfx-lfo .mfx-lane select{width:100%;margin:0}.mfx-lfo .dep{display:flex;align-items:center;gap:8px;font-size:11px;letter-spacing:.06em;opacity:.85}' +
        '.mfx-lfo .dep input{flex:1;min-width:0;accent-color:currentColor}.mfx-lfo .dep span{width:42px;text-align:right}.mfx-lfo .steps{display:grid;grid-template-columns:repeat(16,1fr);gap:2px;margin:-2px 0 10px}' +
        '.mfx-lfo .steps .switch{height:14px;min-width:0;padding:0;border-radius:3px}.mfx-lfo .mfx-lane.off select,.mfx-lfo .mfx-lane.off .dep{opacity:.45}';
      document.head.appendChild(css);
      const card = document.createElement('section'); card.className = 'panel fx-card fx-full mfx-lfo';
      card.innerHTML = '<div class="fx-head"><h3>MOSAIC LFOs</h3></div>';
      const opt = (sel, list, v) => { for (const [val, lab] of list) { const o = document.createElement('option'); o.value = String(val); o.textContent = lab; sel.append(o); } sel.value = String(v); };
      for (let k = 0; k < 3; ++k) {
        const L = () => lfoState().fx.lfo[k];
        const lane = document.createElement('div'); lane.className = 'mfx-lane';
        const on = document.createElement('button'); on.type = 'button'; on.className = 'switch';
        const dest = document.createElement('select'), rate = document.createElement('select'), shape = document.createElement('select');
        for (const x of [dest, rate, shape]) x.className = 'slim';
        dest.title = 'What this LFO moves (switch that effect on too)'; rate.title = 'Cycle length (STEPS: length of one step)'; shape.title = 'Shape';
        opt(dest, LFO_DESTS, L().dest); opt(rate, LFO_RATES, L().div); opt(shape, LFO_SHAPES, L().shape);
        const dep = document.createElement('label'); dep.className = 'dep'; dep.innerHTML = 'DEPTH <input type="range" min="-100" max="100" step="1"><span></span>';
        const range = dep.querySelector('input'), val = dep.querySelector('span');
        const steps = document.createElement('div'); steps.className = 'steps';
        const stepBtns = [...Array(16)].map((_, i) => { const b = document.createElement('button'); b.type = 'button'; b.className = 'switch'; b.title = 'Step ' + (i + 1);
          b.addEventListener('click', () => { const s = L().steps; s[i] = s[i] ? 0 : 1; paint(); lfoSend(); }); steps.append(b); return b; });
        const paint = () => {
          const l = L(); on.textContent = l.on ? 'ON' : 'OFF'; on.classList.toggle('on', !!l.on); lane.classList.toggle('off', !l.on);
          range.value = Math.round(l.depth * 100); val.textContent = (l.depth > 0 ? '+' : '') + Math.round(l.depth * 100) + '%';
          steps.style.display = l.shape === 'steps' ? '' : 'none'; stepBtns.forEach((b, i) => b.classList.toggle('on', !!l.steps[i]));
        };
        on.addEventListener('click', () => { L().on = !L().on; paint(); lfoSend(); });
        dest.addEventListener('change', () => { L().dest = dest.value; lfoSend(); });
        rate.addEventListener('change', () => { L().div = Number(rate.value); lfoSend(); });
        shape.addEventListener('change', () => { L().shape = shape.value; paint(); lfoSend(); });
        range.addEventListener('input', () => { L().depth = Number(range.value) / 100; paint(); lfoSend(); });
        range.addEventListener('dblclick', () => { L().depth = 0.5; paint(); lfoSend(); });
        lane.append(on, dest, rate, shape, dep); card.append(lane, steps); paint();
      }
      const note = document.createElement('p'); note.className = 'fx-note';
      note.textContent = 'Three LFOs locked to your DAW’s tempo and bar. Each moves one FX control around where its knob is set (DEPTH below zero moves it the other way). STEPS plays a 16-step pattern, LFO SEQ style: lit steps push the control up by DEPTH. The effect being moved needs to be switched on.';
      card.append(note);
      motion.after(card);
    };
    // in the FX Suite the X/Y pad's left-right axis (the synth's layer A filter) has nothing to move: say so on the card
    const xyNote = () => { const h = [...document.querySelectorAll('.fx-card h3')].find((e) => e.textContent.trim() === 'X/Y MORPH'); const n = h && h.closest('.fx-card').querySelector('.fx-note');
      if (n && !n.dataset.fxo) { n.dataset.fxo = '1'; n.textContent = 'Builds and breakdowns. Bottom to top (DUB WASH): DUB SPACE ECHO and SPRING TANK come in and grow (echo wet, regen and splash); at the very bottom both switch off. In Mosaic FX Suite the left-right axis (the synth’s filter) has nothing to move.'; } };
    const reveal = () => document.documentElement.classList.add('fx-ready');
    setTimeout(reveal, 5000);   // safety: never leave the window blank
    window.addEventListener('load', () => setTimeout(toFx, 120));
  }

  /* ---------- the project's saved sound: Mosaic starts from it (it reads its last state at start-up) ---------- */
  try {
    const init = window.__JUCE__.initialisationData || {}, saved = init.mosaicState && init.mosaicState[0];
    if (saved && saved.length > 2) localStorage.setItem('continuum-mosaic-last-state-v2', saved);
  } catch (e) { /* no saved state: Mosaic starts as it would in a browser */ }
  J.addEventListener('restore', (r) => { try { if (r.state && r.state.length > 2) { localStorage.setItem('continuum-mosaic-last-state-v2', r.state);
    if (FXO) { const l = (JSON.parse(r.state).fx || {}).lfo; if (Array.isArray(l)) sessionStorage.setItem('mosaicfx-lfo', JSON.stringify(l)); } } } catch (e) {} location.reload(); });
  // MIDI comes from the host (sample-accurate), not from the page's own Web MIDI
  try { Object.defineProperty(navigator, 'requestMIDIAccess', { value: undefined, configurable: true }); } catch (e) { /* read-only: harmless */ }
  // downloads (WAV, MIDI, presets, banks) become save dialogs
  const realClick = HTMLAnchorElement.prototype.click;
  HTMLAnchorElement.prototype.click = function () {
    if (this.download && /^(blob|data):/.test(this.href)) {
      const name = this.download;
      fetch(this.href).then((r) => r.arrayBuffer()).then((buf) => {
        const u8 = new Uint8Array(buf); let bin = ''; for (let i = 0; i < u8.length; i += 32768) bin += String.fromCharCode.apply(null, u8.subarray(i, i + 32768));
        J.emitEvent('save', { name, data: btoa(bin) });
      });
      return;
    }
    return realClick.call(this);
  };
  // imports (presets, user banks, .hlx, audio, wavetables): a native open dialog, since the page's own file picker
  // does not open reliably inside a host; the chosen file goes back into the same <input> as if picked there
  const realInputClick = HTMLInputElement.prototype.click, opening = new Map(); let openId = 0;
  HTMLInputElement.prototype.click = function () {
    if (this.type !== 'file') return realInputClick.call(this);
    const id = ++openId; opening.set(id, this);
    J.emitEvent('open', { id, accept: this.accept || '', multiple: !!this.multiple });
  };
  J.addEventListener('opened', (r) => {
    const input = opening.get(r.id); opening.delete(r.id);
    if (!input || !r.files || !r.files.length) return;
    try {
      const dt = new DataTransfer();
      r.files.forEach((f) => {
        const bin = atob(f.data), u8 = new Uint8Array(bin.length); for (let i = 0; i < bin.length; i++) u8[i] = bin.charCodeAt(i);
        dt.items.add(new File([u8], f.name, { type: /\.json$/i.test(f.name) ? 'application/json' : '' }));
      });
      input.files = dt.files;
      input.dispatchEvent(new Event('input', { bubbles: true }));
      input.dispatchEvent(new Event('change', { bubbles: true }));
    } catch (e) { console.error(e); }
  });

  /* ---------- the plugin's audio clock ---------- */
  let clk = { t: 0, sr: 48000, offline: false, wall: performance.now() };
  J.addEventListener('clock', (c) => { clk = Object.assign({}, c, { wall: performance.now() }); });
  const now = () => clk.offline ? clk.t : clk.t + Math.min(0.25, (performance.now() - clk.wall) / 1000);

  /* ---------- messages to the plugin, batched per task ---------- */
  let q = [];
  const flush = () => { if (!q.length) return; const list = q; q = []; J.emitEvent('msg', { list }); };
  const send = (m) => { q.push(m); if (q.length === 1) Promise.resolve().then(flush); };
  MP.send = send;

  /* ---------- stand-ins for Web Audio objects Mosaic touches but no longer needs ---------- */
  const param = () => ({ value: 0, defaultValue: 0, setValueAtTime() { return this; }, linearRampToValueAtTime() { return this; }, exponentialRampToValueAtTime() { return this; },
    setTargetAtTime() { return this; }, setValueCurveAtTime() { return this; }, cancelScheduledValues() { return this; }, cancelAndHoldAtTime() { return this; } });
  const PARAMS = new Set(['gain', 'frequency', 'detune', 'Q', 'pan', 'delayTime', 'offset', 'threshold', 'knee', 'ratio', 'attack', 'release', 'playbackRate', 'reduction']);
  function dummy() {
    return new Proxy({ numberOfOutputs: 1, numberOfInputs: 1, channelCount: 2 }, {
      get(t, k) {
        if (k in t) return t[k];
        if (k === 'connect') return (x) => x;
        if (k === 'disconnect' || k === 'start' || k === 'stop' || k === 'setPeriodicWave' || k === 'addEventListener' || k === 'removeEventListener') return () => {};
        if (PARAMS.has(k)) return (t[k] = param());
        if (k === 'port') return (t[k] = { postMessage() {}, onmessage: null, start() {}, close() {} });
        if (k === 'curve' || k === 'buffer' || k === 'onended') return null;
        return undefined;
      },
      set(t, k, v) { t[k] = v; return true; }
    });
  }

  /* ---------- the plugin's output, for Mosaic's scopes, meters and spectrum ---------- */
  const RING = 32768, ring = [new Float32Array(RING), new Float32Array(RING)]; let ringW = 0;
  J.addEventListener('audio', (a) => {
    const bin = atob(a.data), n = bin.length >> 2, u8 = new Uint8Array(n * 4);
    for (let i = 0; i < u8.length; i++) u8[i] = bin.charCodeAt(i);
    const f = new Float32Array(u8.buffer);
    for (let i = 0; i + 1 < n; i += 2) { ring[0][ringW] = f[i]; ring[1][ringW] = f[i + 1]; ringW = (ringW + 1) % RING; }
  });
  const latest = (ch, out, n) => {
    for (let i = 0; i < n; i++) {
      const k = (ringW - n + i + RING * 2) % RING;
      out[i] = ch === 0 ? ring[0][k] : ch === 1 ? ring[1][k] : 0.5 * (ring[0][k] + ring[1][k]);
    }
  };
  // a small real FFT for the analyser's frequency data (Blackman window and smoothing, as the AnalyserNode)
  function fftMag(x) {
    const n = x.length, re = Float64Array.from(x), im = new Float64Array(n);
    for (let i = 1, j = 0; i < n; i++) { let b = n >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) { const t = re[i]; re[i] = re[j]; re[j] = t; } }
    for (let len = 2; len <= n; len <<= 1) { const a = -2 * Math.PI / len, wr = Math.cos(a), wi = Math.sin(a), h = len >> 1;
      for (let i = 0; i < n; i += len) { let cr = 1, ci = 0; for (let k = 0; k < h; k++) { const p = i + k, qq = p + h, xr = re[qq] * cr - im[qq] * ci, xi = re[qq] * ci + im[qq] * cr;
        re[qq] = re[p] - xr; im[qq] = im[p] - xi; re[p] += xr; im[p] += xi; const t = cr * wr - ci * wi; ci = cr * wi + ci * wr; cr = t; } } }
    const m = new Float64Array(n / 2); for (let k = 0; k < n / 2; k++) m[k] = Math.hypot(re[k], im[k]) / n; return m;
  }
  class FakeAnalyser {
    constructor() { this.fftSize = 2048; this.smoothingTimeConstant = 0.8; this.minDecibels = -100; this.maxDecibels = -30; this.ch = -1; this.prev = null; this.channelCount = 2; }
    get frequencyBinCount() { return this.fftSize / 2; }
    connect(x) { return x; } disconnect() {}
    getFloatTimeDomainData(a) { latest(this.ch, a, Math.min(a.length, this.fftSize)); }
    getByteTimeDomainData(a) { const t = new Float32Array(Math.min(a.length, this.fftSize)); latest(this.ch, t, t.length); for (let i = 0; i < t.length; i++) a[i] = Math.max(0, Math.min(255, Math.floor(128 * (1 + t[i])))); }
    _spectrum() {
      const n = this.fftSize, t = new Float32Array(n); latest(this.ch, t, n);
      for (let i = 0; i < n; i++) { const x = i / n; t[i] *= 0.42 - 0.5 * Math.cos(2 * Math.PI * x) + 0.08 * Math.cos(4 * Math.PI * x); }
      const m = fftMag(t), s = this.smoothingTimeConstant;
      if (!this.prev || this.prev.length !== m.length) this.prev = new Float64Array(m.length);
      for (let k = 0; k < m.length; k++) this.prev[k] = s * this.prev[k] + (1 - s) * m[k];
      return this.prev;
    }
    getFloatFrequencyData(a) { const m = this._spectrum(); for (let k = 0; k < a.length && k < m.length; k++) a[k] = m[k] > 0 ? 20 * Math.log10(m[k]) : -Infinity; }
    getByteFrequencyData(a) { const m = this._spectrum(), lo = this.minDecibels, hi = this.maxDecibels;
      for (let k = 0; k < a.length && k < m.length; k++) { const db = m[k] > 0 ? 20 * Math.log10(m[k]) : -1000; a[k] = Math.max(0, Math.min(255, Math.floor(255 / (hi - lo) * (db - lo)))); } }
  }
  const splitter = () => ({ connect(an, out) { if (an instanceof FakeAnalyser) an.ch = out | 0; return an; }, disconnect() {} });
  const master = Object.assign(dummy(), {});
  master.connect = (x) => { if (x instanceof FakeAnalyser) x.ch = -1; return x; };

  /* ---------- the recorder's capture node: the plugin records its own output ---------- */
  const recNodes = new Set(); let recOwner = null;
  J.addEventListener('rec', (m) => {
    if (m.type === 'chunk') { const dec = (s) => { const b = atob(s), u = new Uint8Array(b.length); for (let i = 0; i < b.length; i++) u[i] = b.charCodeAt(i); return new Float32Array(u.buffer); }; m = { type: 'chunk', a: dec(m.a), b: dec(m.b) }; }
    const to = m.type === 'meter' || !recOwner ? recNodes : [recOwner];
    for (const n of to) if (n.port.onmessage) n.port.onmessage({ data: m });
    if (m.type === 'done') recOwner = null;
  });
  const RealWorkletNode = window.AudioWorkletNode;
  window.AudioWorkletNode = function (ctx, name, opts) {
    if (ctx !== fakeCtx) return new RealWorkletNode(ctx, name, opts);
    const node = Object.assign(dummy(), { port: { onmessage: null, postMessage: (m) => { if (m && m.cmd === 'record') recOwner = node; send({ type: 'rec', msg: m }); }, start() {}, close() {} } });
    recNodes.add(node); return node;
  };

  /* ---------- the audio context Mosaic sees ---------- */
  const fakeCtx = {
    get currentTime() { return now(); }, get sampleRate() { return clk.sr; }, state: 'running', baseLatency: 0, outputLatency: 0,
    destination: dummy(), audioWorklet: { addModule: () => Promise.resolve() },
    resume: () => Promise.resolve(), suspend: () => Promise.resolve(), close: () => Promise.resolve(),
    createAnalyser: () => new FakeAnalyser(), createChannelSplitter: splitter, createChannelMerger: dummy, createGain: dummy, createBiquadFilter: dummy,
    createDelay: dummy, createOscillator: dummy, createConstantSource: dummy, createWaveShaper: dummy, createConvolver: dummy, createStereoPanner: dummy,
    createDynamicsCompressor: dummy, createBufferSource: dummy, createMediaStreamSource: dummy, createMediaStreamDestination: dummy, createPeriodicWave: () => ({}),
    createBuffer: (ch, len, sr) => { const d = Array.from({ length: ch }, () => new Float32Array(len)); return { numberOfChannels: ch, length: len, sampleRate: sr, duration: len / sr, getChannelData: (i) => d[i], copyToChannel: (src, i) => d[i].set(src), copyFromChannel: (dst, i) => dst.set(d[i].subarray(0, dst.length)) }; }
  };
  MP.ctx = fakeCtx;

  /* ---------- Mosaic's Engine, playing through the plugin ---------- */
  MP.makeEngine = (Base) => {
  // the page keyboard's lowest note (Mosaic's keyBase: 12 * (octave + 1); octave 1 = C1 by default)
  function keyBaseNow() { const t = (document.getElementById('octLabel') || {}).textContent || ''; const o = parseInt(String(t).replace(/^C/, ''), 10); return Number.isFinite(o) ? 12 * (o + 1) : 24; }

    class PluginEngine extends Base {
      constructor() { super(); this.ctx = fakeCtx; this.audioRenderer = 'worklet'; }
      get renderedUntil() { return now(); } set renderedUntil(v) {}
      ensure(state) {
        if (!this.ready) {
          this.gate = dummy(); this.master = master; this.analyser = new FakeAnalyser();
          this.node = { port: { postMessage: (m) => { if (m && /^(mxsrc|mxmute|xisrc)$/.test(m.type)) return; send(m); }, onmessage: null }, connect() {}, disconnect() {} };   // the matrix bridge's messages are the C++ engines' business here
          this.ready = true;
          if (state) this.setState(state);
        }
        return Promise.resolve();
      }
      unlock() {} boot() { return Promise.resolve(); } installProcessor() { return Promise.resolve(); } buildFx() {}
      gateFx() {} setReverbDecay() {} rampDrive() {} applyBus() {}
      setState(s) {
        if (!s) return; this.state = s;
        if (FXO && s.fx) { if (!MP.lfoCfg) MP.lfoCfg = lfoDefaults(); s.fx.lfo = MP.lfoCfg; }
        try { if (window.MosaicWT) window.MosaicWT.hooks.state(this, s); } catch (e) { /* the TABLE editor only */ }
        // Resonant Elements decides what is in effect (presets switch it on / off, SPACE, an instrument's starting settings)
        try { if (window.MosaicElements) window.MosaicElements.applyState(this, s); } catch (e) { console.error(e); }
        // ORB reads every state too (this class's setState replaces the page Engine's, which ORB's hooks wrap): the pad, the path, ORB ON
        try { if (window.MosaicORB) window.MosaicORB.applyState(this, s); } catch (e) { console.error(e); }
        if (!this.ready) return;
        this.watchOctave();
        const L = s.layers || {};
        send({ type: 'state', slim: this.slimState(s), fx: s.fx || {}, master: s.master, bpm: (s.seq && s.seq.bpm) || 120, name: s.name || '', wtLab: s.wtLab || null,
          formulaLab: s.formulaLab || null, keyBase: keyBaseNow(),
          elementsLab: window.MosaicElements ? Object.assign({}, window.MosaicElements.S) : (s.elementsLab || null),
          aOn: !(L.A && L.A.enabled === false), bOn: !(L.B && L.B.enabled === false), polyphony: s.polyphony || 8, glide: s.glide || 0,
          // ORB (trial 60): its settings, the layers' oscillators (LINK), which engines are on
          orb: s.orb || null, orbLayers: Object.fromEntries(['A', 'B'].filter((k) => L[k]).map((k) => [k, { fmRatio: L[k].fmRatio, fmIndex: L[k].fmIndex, pdDepth: L[k].pdDepth, osc: [(L[k].osc || [])[0] || {}] }])),
          orbOn: { w: !!(s.wtLab && s.wtLab.on), f: !!(s.formulaLab && s.formulaLab.on), e: !!(window.MosaicElements ? window.MosaicElements.S.on : s.elementsLab && s.elementsLab.on) } });
        J.emitEvent('ui', { state: JSON.stringify(s) });
        slotsOut();
      }
      applyFx() { if (this.state) this.setState(this.state); }
      // Formula maps keys from the page keyboard's octave (keyBase): resend when it changes
      watchOctave() {
        if (this.octWatch) return;
        const lab = document.getElementById('octLabel'); if (!lab) { setTimeout(() => this.watchOctave(), 500); return; }
        this.octWatch = new MutationObserver(() => { if (this.state) this.setState(this.state); });
        this.octWatch.observe(lab, { childList: true, characterData: true, subtree: true });
      }
      // TABLE voices are played by the plugin from these same messages
      noteOn(id, note, vel = 100, opts = {}) { if (!this.node) return; try { if (window.MosaicORB) window.MosaicORB.noteOn(this); } catch (e) { /* the pad only */ } send({ type: 'on', id, note, vel, layer: opts.layer || 'A', glide: opts.glide || 0, legato: !!opts.legato, time: opts.time || now() }); }
      noteOff(id, time) { if (this.node) send({ type: 'off', id, time: time || now() }); }
      bend(value) { if (this.node) send({ type: 'bend', value, time: now() }); }
      mod(value) { if (this.node) send({ type: 'mod', value, time: now() }); }
      sustain(on) { if (this.node) send({ type: 'sustain', on: !!on, time: now() }); }
      panic() { if (this.node) send({ type: 'panic' }); this.setGate(1); }
      setGate(value, time) { send({ type: 'gate', value: Math.max(0, Math.min(1, value)), time: time == null ? now() : Math.max(time, now()), cancel: time == null }); }
    }
    const e = new PluginEngine();
    J.addEventListener('meter', (m) => { if (m.ct) MP.ctMeter = m.ct; if (e.onMeter) e.onMeter({ voices: m.voices, cpu: m.cpu, scope: Float32Array.from(m.scope || []) }); });
    // the MOD matrix's routes to the page's own settings (performance macros; TABLE M1-M4, CUTOFF, RES, LEVEL): the C++ voices' sums
    J.addEventListener('mx', (m) => { try { if (window.__mxMac) window.__mxMac({ live: !!m.live, mac: m.mac || [0, 0, 0, 0] }); if (window.__xiX) window.__xiX({ live: !!m.live, x: m.x || null }); } catch (err) { console.error('mx', err); } });
    MP.engine = e;
    // CROSSTALK (trials 106, 109): the SEQ's steps, with the time each plays, go to the plugin's crosstalk
    MP.ctStep = (i, t, dur, on, v) => send({ type: 'ctstep', i, t, dur: dur > 0 ? dur : undefined, on: !!on, v: +v || 0 });
    return e;
  };

  /* ---------- host MIDI the plugin hands over (only while BANK's arpeggiator plays the notes) ---------- */
  const arpOn = () => { try { const b = window.MosaicBank && window.MosaicBank.bank; return !!(b && b.arp && b.arp.active); } catch (e) { return false; } };
  J.addEventListener('midi', (m) => {
    for (const d of m.list || []) {
      try { if (arpOn()) { if (MP.onMidi) MP.onMidi(d); } else if (MP.observeMidi) MP.observeMidi(d); } catch (e) { console.error(e); }
    }
  });
  let lastArp = false;
  setInterval(() => { const a = arpOn(); if (a !== lastArp) { lastArp = a; send({ type: 'arp', on: a }); } }, 100);

  /* ---------- the DAW's transport: tempo, play and stop, and offline renders ---------- */
  // Mosaic's sequencer is started on the DAW's step grid and then kept locked to it: tempo changes, loop jumps and
  // repositioning are followed, not just the first play.
  /* ---------- host parameters: 48 slots, slot i = the SEQ bounce's CC map entry i ---------- */
  const SLOTS = 48, hostLast = new Float64Array(SLOTS).fill(NaN); let names = '', touchUntil = 0;
  // only edits made by hand go back to the host (so Mosaic's own SEQ automation never fights Ableton's)
  const touch = (ms) => () => { touchUntil = Math.max(touchUntil, performance.now() + ms); };
  document.addEventListener('pointerdown', touch(1e9), true); document.addEventListener('pointerup', () => { touchUntil = performance.now() + 400; }, true);
  document.addEventListener('wheel', touch(400), true); document.addEventListener('keydown', touch(400), true);
  function slotsIn(vals) {   // the host's parameter values (every timer frame, and with each offline pump)
    if (!vals || !window.__mosaicSlotIn) return;
    for (let i = 0; i < SLOTS && i < vals.length; i++) {
      const v = +vals[i];
      if (Number.isNaN(hostLast[i])) { hostLast[i] = v; continue; }     // first look: remember, don't apply the host's defaults
      if (Math.abs(v - hostLast[i]) > 1e-7) { hostLast[i] = v; window.__mosaicSlotIn(i, v); }
    }
  }
  function slotsOut() {
    if (!window.__mosaicSlots) return;
    const sl = window.__mosaicSlots(), lab = sl.map((x, i) => 'M' + String(i + 1).padStart(2, '0') + ' ' + (x ? x.label : '-')).join('\n');
    if (lab !== names) { names = lab; J.emitEvent('paramNames', { names: lab.split('\n') }); }
    if (performance.now() > touchUntil) return;
    const out = [];
    sl.forEach((x, i) => { if (!x) return; const r = window.__mosaicSlotOut(i); if (r != null && !(Math.abs(r - hostLast[i]) < 1e-6)) { hostLast[i] = r; out.push([i, r]); } });
    if (out.length) J.emitEvent('paramOut', { list: out });
  }
  J.addEventListener('params', (p) => { try { slotsIn(p.values); } catch (e) { console.error(e); } });

  /* ---------- SEQ FOLLOWS HOST: off = the DAW's play button leaves Mosaic's SEQ alone (for MIDI clips exported by BOUNCE) ---------- */
  let follow = true; try { follow = localStorage.getItem('mosaic-seq-follows-host') !== '0'; } catch (e) { /* no storage */ }
  MP.followHost = () => follow;
  const followStart = Date.now();
  function addFollowButton() {
    // wait for the page to group the SEQ header (TRANSPORT / PATTERN / EXPORT / ... / VIEW): added before that, the button
    // would be moved to the end of the header, and the page's VIEW group (STEPS / ARP) would lose its place
    const grouped = document.querySelector('.page-seq .transport.grp');
    if (!grouped && Date.now() - followStart < 15000) return false;
    const scope = grouped || document;
    const bounce = [...scope.querySelectorAll('button')].find((b) => b.textContent.trim() === 'BOUNCE');
    if (!bounce || document.getElementById('mp-follow')) return !!bounce;
    const b = document.createElement('button'); b.id = 'mp-follow'; b.type = 'button'; b.className = 'switch' + (follow ? ' on' : ''); b.textContent = 'FOLLOW HOST';
    b.title = 'On: pressing play in the DAW plays Mosaic\'s SEQ in time. Off: the DAW only plays what its MIDI clips send (use with BOUNCE MIDI clips).';
    b.onclick = () => { follow = !follow; b.classList.toggle('on', follow); try { localStorage.setItem('mosaic-seq-follows-host', follow ? '1' : '0'); } catch (e) { /* no storage */ }
      const seq = window.__mosaicSequencer; if (!follow && seq && seq.playing && hostPlaying) seq.stop(); };
    bounce.parentNode.insertBefore(b, bounce.nextSibling); return true;
  }
  const followTimer = setInterval(() => { if (addFollowButton()) clearInterval(followTimer); }, 500);

  let hostPlaying = false, lastPpq = 0;
  const lockTo = (t, st, seq, e, force) => {
    const div = Number(st.seq.division || 0.25), beat = 60 / (st.seq.bpm || 120), len = st.seq.length || 16;
    if (!force && seq.step % 2 === 0) {
      // where the next unscheduled step sits on the DAW's grid (even steps fall exactly on it, with or without swing)
      const r = (t.ppq + (seq.next - t.time) / beat) / div, k = Math.round(r);
      const off = Math.abs(r - k) * div * beat, stepOk = ((k % len) + len) % len === seq.step;
      if (off < 0.004 && stepOk) return;
    }
    // the first grid step not yet due
    const ahead = Math.max(0, now() + 0.015 - t.time) / beat;
    const k = Math.ceil((t.ppq + ahead) / div - 1e-9);
    seq.next = t.time + (k * div - t.ppq) * beat; seq.step = ((k % len) + len) % len;
    setLfoAnchor(t, beat, force === 'start');
  };
  // LFO SEQ and the LFO step sequencers count from this anchor. It starts on the DAW's bar line at play, but a loop
  // jump or relocate must not restart them: a pattern longer than the DAW's loop has to keep running through all its
  // steps. So the anchor only moves when it is no longer on the DAW's bar grid (play from a stop, a tempo change).
  let lfoBpm = 0;
  const setLfoAnchor = (t, beat, restart) => {
    const e = MP.engine, want = t.time - t.ppq * beat, bar = 4 * beat, have = e.l8anchor || 0;
    const d = (want - have) / bar, onGrid = Math.abs(d - Math.round(d)) * bar < 0.004;
    if (!restart && onGrid && lfoBpm === t.bpm) return;
    lfoBpm = t.bpm; e.l8anchor = want; send({ type: 'clock', anchor: want });
  };
  J.addEventListener('transport', (t) => {
    const st = window.MosaicBank && window.MosaicBank.getState(), seq = window.__mosaicSequencer, e = MP.engine;
    if (!st || !e) return;
    if (t.hasTempo && t.bpm > 0 && Math.abs((st.seq.bpm || 120) - t.bpm) > 1e-6) { st.seq.bpm = t.bpm; e.setState(st); if (MP.onTempo) MP.onTempo(t.bpm); }
    if (FXO) return;   // Mosaic FX: the tempo is all it takes from the DAW (no notes, no sequencer)
    if (!seq || !t.hasTransport) return;
    if (!follow) {
      if (t.playing) setLfoAnchor(t, 60 / (st.seq.bpm || 120), !hostPlaying);
    } else if (t.playing && !hostPlaying) {
      seq.start();
      setTimeout(() => { if (seq.playing) lockTo(t, st, seq, e, 'start'); }, 0);
    } else if (t.playing && seq.playing) {
      lockTo(t, st, seq, e, t.ppq < lastPpq - 1e-6);   // a jump backwards (loop or relocate): resync at once
    } else if (!t.playing && hostPlaying) seq.stop();
    hostPlaying = t.playing; lastPpq = t.ppq;
  });
  // offline (faster than real time) render: the plugin waits until the sequencer has scheduled up to `until`
  J.addEventListener('pump', (p) => {
    clk = Object.assign({}, clk, { t: p.now, offline: true, wall: performance.now() });
    try { slotsIn(p.params); } catch (err) { console.error(err); }
    try { const e = MP.engine; if (e && e.beforeRender) e.beforeRender(p.until); } catch (err) { console.error(err); }
    flush(); J.emitEvent('pumped', { until: p.until });
  });

  /* ---------- start audio without the START click ----------
     The plugin's sound is made in C++, so there is nothing for a click to unlock: the start screen never shows in the plugin.
     A DAW often builds the window before it is shown, so the START button is not looked for by its visibility, and the
     start is retried until the page says audio is on (and again whenever the window is shown or focused). */
  { const st = document.createElement('style'); st.textContent = 'html.mosaic-plugin:not(.mosaic-start-failed) .overlay{display:none!important}';
    (document.head || document.documentElement).appendChild(st); document.documentElement.classList.add('mosaic-plugin'); }
  const started = () => { const o = document.querySelector('.overlay'); return !!(o && o.hidden && MP.engine && MP.engine.ready); };
  let startTries = 0;
  const autoStart = () => {
    if (started()) { J.emitEvent('ready', {}); return; }
    const b = [...document.querySelectorAll('.overlay button')].find((x) => x.textContent.trim() === 'START');
    if (b) b.click();
    // never leave the window without a way in: if the page has still not started after 8 s, its START button shows again
    if (++startTries === 40) document.documentElement.classList.add('mosaic-start-failed');
    setTimeout(autoStart, 200);
  };
  window.addEventListener('load', () => { J.emitEvent('ready', {}); setTimeout(autoStart, 50); });
  ['visibilitychange', 'focus', 'pageshow'].forEach((ev) => window.addEventListener(ev, () => { if (!started()) autoStart(); }));

  /* ---------- the window reopens where it was closed ----------
     A DAW destroys the plugin window when it is closed, and with it the page; the sound is kept (the project's state), and
     so is the view: the page, LAYER A / B, the keyboard octave, SEQ's STEPS / ARP and the scroll position are sent to the
     plugin as they change, kept with the project, and put back when the window opens again (or the project reloads). */
  if (!FXO) {
    const VIEW_KEY = 'mosaic-plugin-view';
    const readView = () => {
      const scroller = document.querySelector('.page.on');
      const seq = document.querySelector('.sq-switch button.on');
      return { page: (document.querySelector('nav.tabs>button.on[data-page]') || {}).dataset?.page || null,
        layer: (document.querySelector('[data-edit].on') || {}).dataset?.edit || null,
        octave: parseInt(String((document.getElementById('octLabel') || {}).textContent || '').replace(/^C/, ''), 10) || null,
        seq: seq ? seq.dataset.v : null,
        scrollY: Math.round(window.scrollY || 0), pageScroll: scroller ? Math.round(scroller.scrollTop) : 0 };
    };
    let wanted = null;
    try {
      const reloaded = sessionStorage.getItem(VIEW_KEY); sessionStorage.removeItem(VIEW_KEY);
      const init = window.__JUCE__.initialisationData || {}, saved = init.mosaicView && init.mosaicView[0];
      const raw = reloaded || saved;
      if (raw && raw.length > 2) wanted = JSON.parse(raw);
    } catch (e) { wanted = null; }
    // keep the window blank until the view is back, so the opening page does not flash first (never longer than 4 s)
    if (wanted && wanted.page && wanted.page !== 'play') {
      const st = document.createElement('style'); st.textContent = 'html.mosaic-view-restoring body{visibility:hidden!important}';
      (document.head || document.documentElement).appendChild(st); document.documentElement.classList.add('mosaic-view-restoring');
    }
    const shown = () => document.documentElement.classList.remove('mosaic-view-restoring');
    setTimeout(shown, 4000);
    let last = '', restoring = !!wanted;
    const send = () => { if (restoring) return; const v = JSON.stringify(readView()); if (v !== last) { last = v; J.emitEvent('view', { view: v }); } };
    const restore = (tries) => {
      const tab = wanted.page && document.querySelector('nav.tabs>button[data-page="' + wanted.page + '"]');
      if ((!started() || (wanted.page && !tab)) && tries < 60) { setTimeout(() => restore(tries + 1), 100); return; }
      try {
        if (tab && !tab.classList.contains('on')) tab.click();
        const lb = wanted.layer && document.querySelector('[data-edit="' + wanted.layer + '"]');
        if (lb && !lb.classList.contains('on')) lb.click();
        if (wanted.octave) {
          const lab = document.getElementById('octLabel'), oct = lab && lab.parentElement;
          const cur = () => parseInt(String(lab.textContent).replace(/^C/, ''), 10);
          const [up, down] = oct ? oct.querySelectorAll('button') : [];
          for (let k = 0; k < 8 && up && down && cur() !== wanted.octave; k++) (cur() < wanted.octave ? up : down).click();
        }
        const sb = wanted.seq && document.querySelector('.sq-switch button[data-v="' + wanted.seq + '"]');
        if (sb && !sb.classList.contains('on')) sb.click();
      } catch (e) { console.error(e); }
      requestAnimationFrame(() => requestAnimationFrame(() => {
        try { window.scrollTo(0, wanted.scrollY || 0); const p = document.querySelector('.page.on'); if (p) p.scrollTop = wanted.pageScroll || 0; } catch (e) { /* layout only */ }
        restoring = false; shown(); send();
      }));
    };
    window.addEventListener('load', () => { if (wanted) restore(0); else send(); });
    setInterval(send, 500);
    window.addEventListener('pagehide', () => { restoring = false; send(); });
    // the project reloads the page (restore, above): the view stays as it is
    J.addEventListener('restore', () => { try { sessionStorage.setItem(VIEW_KEY, JSON.stringify(readView())); } catch (e) { /* no storage */ } });
  }
})();
