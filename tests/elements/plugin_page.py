import json, http.server, threading, functools, time
from playwright.sync_api import sync_playwright
import os; D='/home/claude/mosaic_plugin/tests/elements'; h = functools.partial(http.server.SimpleHTTPRequestHandler, directory=D); h.log_message = lambda *a: None
srv = http.server.ThreadingHTTPServer(('127.0.0.1', 8851), h); threading.Thread(target=srv.serve_forever, daemon=True).start()
FJ = open(D+'/fakejuce.js').read(); ok = lambda c: 'PASS' if c else 'FAIL'
with sync_playwright() as p:
    br = p.chromium.launch(executable_path='/usr/bin/google-chrome'); pg = br.new_page(viewport={'width': 1440, 'height': 900}); errs = []
    pg.on('pageerror', lambda e: errs.append(str(e))); pg.add_init_script(FJ)
    pg.goto('http://127.0.0.1:8851/new53.html'); time.sleep(6)
    lab = lambda: pg.evaluate('() => (window.__OUT.lastState || {}).elementsLab')
    print(ok(pg.evaluate("() => document.querySelector('.overlay').hidden")), 'plugin page started by itself (no START)')
    pg.click('nav.tabs>button[data-page="elements"]'); time.sleep(0.8)
    pg.select_option('.re-inst select', 'gong'); time.sleep(1.2)
    pg.click('.re-chip >> nth=0'); time.sleep(1.5); L = lab()
    print(ok(L and L['on'] and L['inst'] == 'gong' and L['mode'] == 'solo' and L['space'] == 'temple'), 'gong preset -> C++ gets elementsLab', {k: L[k] for k in ('on', 'inst', 'excite', 'mode', 'space')} if L else L)
    fxw = pg.evaluate('() => (window.__OUT.lastState || {}).fx.reverbWet'); print(ok(fxw == 0.34), 'its SPACE reaches the plugin FX: reverbWet', fxw)
    pg.evaluate("() => window.MosaicElements.bridge.load('Init')"); time.sleep(1.5); L = lab()
    print(ok(L and not L['on']), 'Init -> Elements off in the plugin:', L and L['on'])
    pg.click('.re-engine .re-row >> nth=0 >> button.switch >> nth=0'); time.sleep(1); pg.evaluate("() => window.MosaicElements.bridge.load('Acid Line')"); time.sleep(1.5); L = lab()
    ui = json.loads(pg.evaluate('() => window.__OUT.ui'))
    print(ok(L and L['on'] and ui.get('elementsLab', {}).get('on')), 'on by hand, then Acid Line: still on, and in the project state:', L and L['on'], ui.get('elementsLab', {}).get('on'))
    # BREATH & AIR (trial 57): a breath preset reaches the C++ with its breath settings
    pg.select_option('.re-inst select', 'fujara'); time.sleep(1.2); pg.click('.re-chip >> nth=0'); time.sleep(1.5); L = lab()
    print(ok(L and L['on'] and L['inst'] == 'fujara' and L['excite'] == 'cascade' and 'air' in L and 'overblow' in L), 'fujara Rozfuk -> C++ gets elementsLab', {k: L.get(k) for k in ('inst', 'excite', 'air', 'overblow', 'vibrato', 'space')} if L else L)
    pg.select_option('.re-inst select', 'naf'); time.sleep(1.2); pg.click('.re-chip >> nth=0'); time.sleep(1.5); L = lab()
    print(ok(L and L['inst'] == 'naf' and L['snap'] is True and L['space'] == 'canyon'), 'Native Flute Canyon Call: SNAP on, CANYON', {k: L.get(k) for k in ('inst', 'snap', 'tonic', 'space')} if L else L)
    # BREATH PHRASES (trial 59): a phrase preset reaches the C++ with the phrase read into arrays
    pg.select_option('.re-inst select', 'didgeridoo'); time.sleep(1.2)
    pg.evaluate("() => [...document.querySelectorAll('.re-chip')].find(b => b.textContent === 'Arnhem Gallop').click()"); time.sleep(1.5); L = lab()
    print(ok(L and L['mouth'] and len(L.get('mCode', [])) == 12 and L.get('mCycle') == 4 and len(L.get('mVel', [])) == 12), 'phrase preset -> C++ gets the phrase', {k: (L.get(k) if not isinstance(L.get(k), list) else len(L.get(k))) for k in ('mName', 'mouth', 'mCode', 'mCycle', 'mMode')} if L else L)
    # ORB (trial 60): ORB ON in the plugin's page reaches the C++ with its settings, the layers for LINK, the engines that are on
    pg.click('nav.tabs>button[data-page="orb"]'); time.sleep(1); pg.click('.orb-on'); time.sleep(4)
    pg.evaluate("() => __orbPut({ orbit: true, shape: 22, focus: 0.8, osc: { link: 'A', ratio: 2 } })"); time.sleep(1.5)
    S = pg.evaluate('() => window.__OUT.lastState || {}')
    o = S.get('orb') or {}
    print(ok(o.get('on') and o.get('shape') == 22 and o.get('focus') == 0.8 and o.get('osc', {}).get('link') == 'A' and 'A' in (S.get('orbLayers') or {}) and S.get('orbOn', {}).get('e') and S.get('orbOn', {}).get('w')),
          'ORB ON -> C++ gets orb, orbLayers, orbOn', {k: o.get(k) for k in ('on', 'shape', 'focus')}, S.get('orbOn'), list((S.get('orbLayers') or {}).keys()))
    print('page errors:', errs); br.close()
