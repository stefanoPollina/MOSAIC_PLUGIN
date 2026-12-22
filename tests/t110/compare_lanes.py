"""Lane parity (trials 80/87, later 106-109): the C++ voice engine's lane outputs vs the page's 'mosaic-voice' worklet outputs 1 and 2 (and 3).
Needs the server of compare_voice.py (MOSAIC_WEB with mosaic-voice.js), RENDER_LANES, STATES."""
import asyncio, json, os, struct, subprocess, sys
sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..'))
from playwright.async_api import async_playwright
SERVER = os.environ.get('MOSAIC_WEB', 'http://localhost:8791'); RENDER = os.environ.get('RENDER_LANES', '/tmp/render_lanes')
STATES = json.load(open(os.environ['STATES']))
JS = """async ([state, events, seed, secs]) => {
  let src = await (await fetch('/mosaic-voice.js')).text();
  src = `let __s=${seed}; Math.random=function(){__s|=0;__s=__s+0x6D2B79F5|0;let t=Math.imul(__s^__s>>>15,1|__s);t=t+Math.imul(t^t>>>7,61|t)^t;return((t^t>>>14)>>>0)/4294967296;};` + src;
  const ctx = new OfflineAudioContext(16, 48000*secs, 48000);
  await ctx.audioWorklet.addModule(URL.createObjectURL(new Blob([src],{type:'text/javascript'})));
  const n = new AudioWorkletNode(ctx,'mosaic-voice',{numberOfInputs:0, numberOfOutputs:4, outputChannelCount:[2,4,8,4]});
  const m = ctx.createChannelMerger(16);
  const s1 = ctx.createChannelSplitter(4), s2 = ctx.createChannelSplitter(8), s3 = ctx.createChannelSplitter(4);
  n.connect(s1, 1); n.connect(s2, 2); n.connect(s3, 3);
  for (let c = 0; c < 4; c++) s1.connect(m, c, c); for (let c = 0; c < 8; c++) s2.connect(m, c, 4 + c); for (let c = 0; c < 4; c++) s3.connect(m, c, 12 + c);
  m.connect(ctx.destination);
  n.port.postMessage({type:'state', state});
  for (const e of events) n.port.postMessage(e);
  await new Promise(r=>setTimeout(r,80));
  const b = await ctx.startRendering(); const N = b.length, o = new Array(N*16);
  for (let c = 0; c < 16; c++) { const d = b.getChannelData(c); for (let i = 0; i < N; i++) o[i*16+c] = d[i]; } return o;
}"""
from compare_voice import chord, melody, ev_lines
async def main():
  names = sys.argv[1:] or list(STATES)
  async with async_playwright() as p:
    b = await p.chromium.launch(executable_path='/usr/bin/google-chrome'); pg = await b.new_page(); await pg.goto(SERVER + '/index.html')
    bad = 0
    for i, name in enumerate(names):
      state = json.loads(STATES[name]); seed = 1000 + i; secs = 2.2
      evs = chord([48, 60, 64, 67]) if i % 2 == 0 else melody()
      js = await pg.evaluate(JS, [state, evs, seed, secs])
      open('/tmp/l_state.json','w').write(json.dumps(state)); open('/tmp/l_ev.txt','w').write(ev_lines(evs))
      subprocess.run([RENDER, '/tmp/l_state.json', '/tmp/l_ev.txt', str(secs), str(seed), '/tmp/l_out.raw'], check=True)
      raw = open('/tmp/l_out.raw','rb').read(); cpp = struct.unpack(f'{len(raw)//4}f', raw)
      per = [max(abs(js[k*16+c] - cpp[k*16+c]) for k in range(len(js)//16)) for c in range(16)]
      live = [c for c in range(16) if any(abs(js[k*16+c]) > 1e-9 for k in range(0, len(js)//16, 7))]
      d = max(per); ok = d < 1e-6; bad += not ok
      print(f"{'OK  ' if ok else 'DIFF'} {name[:30]:30} live channels {live}  max diff {d:.2e}" + ('' if ok else f'  per channel {[f"{x:.1e}" for x in per]}'))
    print(f'\n{len(names)-bad}/{len(names)} identical'); await b.close()
asyncio.run(main())
