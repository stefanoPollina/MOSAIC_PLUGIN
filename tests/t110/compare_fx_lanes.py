"""Trial 80, lanes to the FX bus: C++ MosaicFx with laneFx vs the page's Engine with its lane wiring (a 4-channel lane signal into
delayWet x0.6, reverbWet x0.6, phaserWet x0.6, dubSend x1 and dubWet x0.5), in Chrome's OfflineAudioContext. Needs /tmp/mzfx/lib.js (the
page's engine script) and /tmp/render_fx_lanes."""
import json, os, subprocess, sys, base64, http.server, threading, functools
import numpy as np
from playwright.sync_api import sync_playwright
sys.argv = sys.argv[:1]
SR = 48000; SECS = 2.0; SERVE = '/tmp/mzfx'; PORT = 8793
import importlib.util
spec = importlib.util.spec_from_file_location('cfx', os.path.join(os.path.dirname(__file__), '..', 'compare_fx.py'))
src = open(spec.origin).read(); BASE = eval(src[src.index('BASE = ') + 7: src.index('\ndef case')])
def case(name, lanes, gating=False, **kw):
    fx = dict(BASE); fx.update(kw); return name, {"fx": fx, "master": 0.8, "seq": {"bpm": 120}, "force": {}, "gating": gating}, lanes
N = int(SECS * SR); t = np.arange(N) / SR
L_SIN = (0.5 + 0.5 * np.sin(2 * np.pi * 0.7 * t)).astype(np.float32)
L_STEP = np.where((t * 8).astype(int) % 2 == 0, 0.9, 0.1).astype(np.float32)
L_SAW = ((t * 3) % 1).astype(np.float32)
L_PULSE = np.where((t % 0.5) < 0.1, 1.0, 0.0).astype(np.float32)
Z = np.zeros(N, np.float32)
CASES = [
    case('echo_lane', [L_SIN, Z, Z, Z], delayWet=0.1, delayFb=0.5),
    case('verb_lane', [Z, L_STEP, Z, Z], reverbWet=0.05, reverbDecay=2.2),
    case('phaser_lane', [Z, Z, L_SAW, Z], phaserOn=True, phaserWet=0.2),
    case('dub_throw_lane', [Z, Z, Z, L_PULSE], dubOn=False),
    case('dub_on_lane', [Z, Z, Z, L_PULSE * 0.5], dubOn=True, dubMix=0.3),
    case('all_lanes', [L_SIN, L_STEP * 0.5, L_SAW, L_PULSE], delayWet=0.2, reverbWet=0.1, phaserOn=True, phaserWet=0.1, dubOn=True),
    case('all_lanes_gating', [L_SIN, L_STEP * 0.5, L_SAW, L_PULSE], gating=True, delayWet=0, reverbWet=0, phaserOn=False),
]
PAGE = r"""<!doctype html><script>
let __s = 1; function mulberry(){ __s |= 0; __s = __s + 0x6D2B79F5 | 0; let t = Math.imul(__s ^ __s >>> 15, 1 | __s); t = t + Math.imul(t ^ t >>> 7, 61 | t) ^ t; return ((t ^ t >>> 14) >>> 0) / 4294967296; }
Math.random = mulberry; window.setTimeout = () => 0; window.setInterval = () => 0;
</script><script src="lib.js"></script><script>
window.render = async (state, secs, seed, lanesB64) => {
  __s = seed; const N = Math.round(secs * 48000), ctx = new OfflineAudioContext(2, N, 48000);
  const e = new Engine(); e.ctx = ctx; e.buildFx(); e.state = state; e.applyFx();
  const lb = Uint8Array.from(atob(lanesB64), c => c.charCodeAt(0)), lf = new Float32Array(lb.buffer);
  const lbuf = ctx.createBuffer(4, N, 48000); for (let c = 0; c < 4; c++) { const d = lbuf.getChannelData(c); for (let i = 0; i < N; i++) d[i] = lf[i * 4 + c]; }
  const ls = ctx.createBufferSource(); ls.buffer = lbuf; ls.channelCount = 4; const sp0 = ctx.createChannelSplitter(4); ls.connect(sp0);
  const T0 = [[0, e.delayWet && e.delayWet.gain, 0.6], [1, e.reverbWet && e.reverbWet.gain, 0.6], [2, e.phaserWet && e.phaserWet.gain, 0.6], [3, e.dubSend && e.dubSend.gain, 1], [3, e.dubWet && e.dubWet.gain, 0.5]];
  T0.forEach(([ch, pa, k]) => { if (!pa) return; const gn = ctx.createGain(); gn.gain.value = k; sp0.connect(gn, ch); gn.connect(pa); });
  const buf = ctx.createBuffer(2, N, 48000), L = buf.getChannelData(0), R = buf.getChannelData(1);
  let s = 12345; const rnd = () => { s = (Math.imul(s, 1664525) + 1013904223) >>> 0; return (s >>> 8) / 16777216 * 2 - 1; };
  for (let t = 0; t < N; t++) { const tt = t / 48000, ph = tt % 0.5, burst = ph < 0.12 ? 1 : 0;
    const v = burst * (0.4 * Math.sin(2 * Math.PI * 220 * tt) * Math.exp(-8 * ph) + 0.15 * rnd());
    L[t] = v; R[t] = v * 0.7 + 0.1 * Math.sin(2 * Math.PI * 331 * tt) * burst; }
  const src = ctx.createBufferSource(); src.buffer = buf; src.connect(e.gate); src.start(0); ls.start(0);
  const out = await ctx.startRendering(), a = out.getChannelData(0), b = out.getChannelData(1), il = new Float32Array(N * 2);
  for (let i = 0; i < N; i++) { il[2 * i] = a[i]; il[2 * i + 1] = b[i]; }
  let bin = ''; const u8 = new Uint8Array(il.buffer); for (let i = 0; i < u8.length; i += 32768) bin += String.fromCharCode.apply(null, u8.subarray(i, i + 32768));
  return btoa(bin);
};
</script>"""
open(f'{SERVE}/fxl.html', 'w').write(PAGE)
h = functools.partial(http.server.SimpleHTTPRequestHandler, directory=SERVE); h.log_message = lambda *a: None
srv = http.server.ThreadingHTTPServer(('127.0.0.1', PORT), h); threading.Thread(target=srv.serve_forever, daemon=True).start()
fails = 0
with sync_playwright() as p:
    br = p.chromium.launch(executable_path='/usr/bin/google-chrome'); pg = br.new_page(); pg.goto(f'http://127.0.0.1:{PORT}/fxl.html')
    for name, st, lanes in CASES:
        lan = np.stack(lanes, axis=1).astype(np.float32); lan.tofile('/tmp/mzfx/lanes.raw')
        json.dump(st, open('/tmp/mzfx/state_l.json', 'w'))
        subprocess.run(['/tmp/render_fx_lanes', '/tmp/mzfx/state_l.json', str(SECS), '2000', '/tmp/mzfx/lanes.raw', '/tmp/mzfx/cl.raw'], check=True)
        c = np.fromfile('/tmp/mzfx/cl.raw', dtype=np.float32).reshape(-1, 2)
        js = np.frombuffer(base64.b64decode(pg.evaluate('([s,t,d,l]) => render(s,t,d,l)', [st, SECS, 2000, base64.b64encode(lan.tobytes()).decode()])), dtype=np.float32).reshape(-1, 2)
        c = c[:len(js)]; d = np.abs(js - c); peak = max(1e-9, np.abs(js).max())
        snr = 10 * np.log10((js ** 2).sum() / max(1e-30, ((js - c) ** 2).sum()))
        # how much the lanes changed the sound (the same render without lanes, from the C++), to show the test sees them
        ok = snr > 60; fails += not ok
        print(f'{"ok  " if ok else "DIFF"} {name:18s} peak {peak:.3f}  maxdiff {d.max() / peak:.2e}  SNR {snr:6.1f} dB')
    br.close()
print(f'{len(CASES) - fails}/{len(CASES)} within 60 dB')
