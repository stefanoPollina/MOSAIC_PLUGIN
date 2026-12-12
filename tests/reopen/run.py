"""python3 run.py page.html : session 1 changes the view, session 2 reopens with the project's state, as the DAW does."""
import sys, json, http.server, threading, functools, os, time
from playwright.sync_api import sync_playwright
page_path = os.path.abspath(sys.argv[1]); D = os.path.dirname(page_path); NAME = os.path.basename(page_path)
h = functools.partial(http.server.SimpleHTTPRequestHandler, directory=D); h.log_message = lambda *a: None
srv = http.server.ThreadingHTTPServer(('127.0.0.1', 8833), h); threading.Thread(target=srv.serve_forever, daemon=True).start()
FJ = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'fakejuce.js')).read()
def state(pg, tag):
    return pg.evaluate("""() => ({ overlay: !(document.querySelector('.overlay')||{hidden:true}).hidden && getComputedStyle(document.querySelector('.overlay')).display!=='none',
      tab: (document.querySelector('nav.tabs>button.on')||{}).dataset?.page, layer: (document.querySelector('#layerChip')||{}).textContent,
      octave: (document.querySelector('#octLabel')||{}).textContent, scroll: Math.round(scrollY), pageScroll: Math.round((document.querySelector('.page.on')||{}).scrollTop||0), name: (document.querySelector('.brand')||{}).textContent && null, view: window.__OUT.view || null })""")
with sync_playwright() as p:
    br = p.chromium.launch(); ctx = br.new_context(viewport={'width': 1440, 'height': 900}); 
    pg = ctx.new_page(); pg.add_init_script(FJ); pg.goto(f'http://127.0.0.1:8833/{NAME}'); time.sleep(6)
    print('open 1     ', state(pg, 1))
    pg.click('nav.tabs>button[data-page="seq"]'); time.sleep(0.5)
    try: pg.evaluate("() => { const b=[...document.querySelectorAll('button')].find(x=>/^B$|LAYER B|EDIT B/.test(x.textContent.trim())); if(b) b.click(); }")
    except Exception as e: print(e)
    pg.evaluate("() => { for (let k=0;k<2;k++) document.querySelector('#octLabel').parentElement.querySelector('button').click(); }")
    pg.mouse.move(700,500); pg.mouse.wheel(0, 400); time.sleep(1.5)
    print('changed    ', state(pg, 1))
    ui = pg.evaluate('() => window.__OUT.ui'); view = pg.evaluate('() => window.__OUT.view')
    pg.close()   # the DAW closes the window: the page is gone; the project keeps uiState (+ view, if sent)
    init = {'mosaicState': [ui or '']}
    if view: init['mosaicView'] = [json.dumps(view) if not isinstance(view, str) else view]
    pg = ctx.new_page(); pg.add_init_script('sessionStorage.setItem("__init", %s)' % json.dumps(json.dumps(init))); pg.add_init_script(FJ)
    t = time.time(); pg.goto(f'http://127.0.0.1:8833/{NAME}')
    seen_overlay = 0
    for k in range(12):
        time.sleep(0.5); s = state(pg, 2); seen_overlay += s['overlay']
        if not s['overlay'] and k > 3: break
    print('reopen     ', s, 'after %.1fs' % (time.time() - t), '| start screen seen in', seen_overlay, 'samples')
    pg.screenshot(path=os.path.join(os.path.dirname(os.path.abspath(__file__)), NAME + '.reopen.png'))
    br.close()
