import http.server, threading, functools, time, json
from playwright.sync_api import sync_playwright
import os; D=os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'ui')
h = functools.partial(http.server.SimpleHTTPRequestHandler, directory=D); h.log_message = lambda *a: None
srv = http.server.ThreadingHTTPServer(('127.0.0.1', 0), h); threading.Thread(target=srv.serve_forever, daemon=True).start()
FJ = """(() => { const L = {}; window.__OUT = { types: {}, states: [] };
 window.__JUCE__ = { initialisationData: {}, backend: {
  addEventListener(n, f) { (L[n] = L[n] || []).push(f); return [n, f]; }, removeEventListener() {},
  emitEvent(n, d) { if (n === 'msg') (d.list || []).forEach((m) => { window.__OUT.types[m.type] = (window.__OUT.types[m.type] || 0) + 1; if (m.type === 'state') window.__OUT.states.push(m); }); } } };
 window.__fire = (n, d) => (L[n] || []).forEach((f) => f(d));
 let t = 0; setInterval(() => { t += 0.016; window.__fire('clock', { t, sr: 48000, offline: false }); }, 16); })();"""
ok = lambda c: 'PASS' if c else 'FAIL'
with sync_playwright() as p:
    br = p.chromium.launch(); pg = br.new_page(viewport={'width': 1440, 'height': 900}); errs = []
    pg.on('pageerror', lambda e: errs.append(str(e))); pg.add_init_script(FJ)
    pg.goto(f'http://127.0.0.1:{srv.server_port}/index.html'); time.sleep(6)
    print(ok(pg.evaluate('() => !!(window.MosaicPlugin && window.__xiX && window.__mxMac)')), 'plugin page up, with the matrix bridge hooks')
    pg.evaluate("""() => { const st = MosaicBank.getState(); st.mod[0] = Object.assign({}, st.mod[0], { src: 'lfo1', dest: 'wtcut', amount: 0.5, target: 'both' });
      st.mod[1] = Object.assign({}, st.mod[1], { src: 'lfo2', dest: 'mac2', amount: 0.5, target: 'both' });
      st.wtLab = Object.assign(JSON.parse(JSON.stringify(MosaicWT.S)), { on: true, cutoff: 1000 }); const a = MosaicBank.adapter; a.set('chorus', a.get('chorus')); }""")
    time.sleep(1); n0 = len(pg.evaluate('() => window.__OUT.states'))
    cuts = []
    for k in range(8):
        x = [0]*17; x[14] = 0.3 * (1 if k % 2 else -1)
        pg.evaluate("(x) => window.__fire('mx', { live: true, mac: [0, 0.4, 0, 0], x })", x); time.sleep(0.12)
        cuts.append(round(pg.evaluate("() => MosaicBank.getState().wtLab.cutoff")))
    sent = pg.evaluate('() => window.__OUT.states.slice(%d).map(m => m.wtLab && m.wtLab.cutoff)' % n0)
    print(ok(len(set(cuts)) > 1 and 1000 not in cuts[1:]), 'C++ sums move TABLE CUTOFF around its knob:', cuts)
    print(ok(any(v and v != 1000 for v in sent)), 'and the plugin gets those states:', sorted(set(round(v) for v in sent if v))[:6])
    mac = pg.evaluate("() => MosaicBank.getState().professionalPerformance && MosaicBank.getState().professionalPerformance.macros")
    print('macros now', mac)
    pg.evaluate("() => { const st = MosaicBank.getState(); st.mod[0].amount = 0; st.mod[1].amount = 0; const a = MosaicBank.adapter; a.set('chorus', a.get('chorus')); }"); time.sleep(1)
    print(ok(abs(pg.evaluate("() => MosaicBank.getState().wtLab.cutoff") - 1000) < 1e-6), 'routes off: TABLE CUTOFF back to 1000')
    t = pg.evaluate('() => window.__OUT.types'); print(ok(not any(k in t for k in ('mxsrc', 'mxmute', 'xisrc'))), 'no matrix-bridge chatter sent to C++:', t)
    print(ok(not errs), 'page errors:', errs[:3]); br.close()
