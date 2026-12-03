"""python3 chrome_render.py cases.json outdir : renders each case through the page's real Formula processor in Chrome (offline, 48 kHz)."""
import json, sys, os, base64, http.server, threading, functools
import numpy as np
from playwright.sync_api import sync_playwright
D = os.path.dirname(os.path.abspath(__file__)); PORT = 8811
h = functools.partial(http.server.SimpleHTTPRequestHandler, directory=D); h.log_message = lambda *a: None
srv = http.server.ThreadingHTTPServer(('127.0.0.1', PORT), h); threading.Thread(target=srv.serve_forever, daemon=True).start()
cases = json.load(open(sys.argv[1])); out = sys.argv[2]; os.makedirs(out, exist_ok=True)
with sync_playwright() as p:
    br = p.chromium.launch(); pg = br.new_page(); pg.goto(f'http://127.0.0.1:{PORT}/h.html')
    for c in cases:
        a = np.frombuffer(base64.b64decode(pg.evaluate('([e,s]) => render(e,s)', [c['events'], c['secs']])), dtype=np.float32)
        a.tofile(f"{out}/{c['name']}.f32"); print(c['name'], 'peak %.3f' % np.abs(a).max(), flush=True)
    br.close()
