import sys, json, http.server, threading, functools, os, time
from playwright.sync_api import sync_playwright
D=os.path.dirname(os.path.abspath(__file__)); h = functools.partial(http.server.SimpleHTTPRequestHandler, directory=D); h.log_message = lambda *a: None
srv = http.server.ThreadingHTTPServer(('127.0.0.1', 8834), h); threading.Thread(target=srv.serve_forever, daemon=True).start()
FJ = open(D+'/fakejuce.js').read()
HIDDEN_START = "document.addEventListener('DOMContentLoaded',()=>{const s=document.createElement('style');s.textContent='.overlay-card button{display:none!important}';document.head.appendChild(s);});"
with sync_playwright() as p:
    br = p.chromium.launch()
    # 1) a START button that is in the page but not visible (as in a DAW window built before it is shown)
    for f in ['old', 'new']:
        pg = br.new_page(); pg.add_init_script(FJ); pg.add_init_script(HIDDEN_START); pg.goto(f'http://127.0.0.1:8834/{f}.html'); time.sleep(6)
        print(f, 'START button hidden -> audio started:', pg.evaluate("() => document.querySelector('.overlay').hidden"), '| status:', pg.evaluate("() => (document.querySelector('.status')||{}).textContent"))
        pg.close()
    # 2) scroll position, in a small window
    ctx = br.new_context(viewport={'width': 1000, 'height': 640})
    pg = ctx.new_page(); pg.add_init_script(FJ); pg.goto('http://127.0.0.1:8834/new.html'); time.sleep(5)
    pg.click('nav.tabs>button[data-page="fx"]'); time.sleep(0.5)
    found = pg.evaluate("""() => { const c=[document.scrollingElement,...document.querySelectorAll('*')].filter(e=>e.scrollHeight>e.clientHeight+20 && /(auto|scroll)/.test(getComputedStyle(e).overflowY)||e===document.scrollingElement);
       return c.slice(0,6).map(e=>[e.tagName+'.'+String(e.className).slice(0,40), e.scrollHeight, e.clientHeight]); }""")
    print('scrollers on FX:', found)
    pg.mouse.move(500, 400); pg.mouse.wheel(0, 700); time.sleep(1.5)
    v = pg.evaluate('() => window.__OUT.view'); ui = pg.evaluate('() => window.__OUT.ui'); print('view sent:', v); pg.close()
    pg = ctx.new_page(); pg.add_init_script('sessionStorage.setItem("__init", %s)' % json.dumps(json.dumps({'mosaicState':[ui], 'mosaicView':[v]}))); pg.add_init_script(FJ)
    pg.goto('http://127.0.0.1:8834/new.html'); time.sleep(5)
    print('reopened :', pg.evaluate("() => ({tab:document.querySelector('nav.tabs>button.on').dataset.page, scrollY:Math.round(scrollY), pageScroll:Math.round(document.querySelector('.page.on').scrollTop)})"))
    pg.screenshot(path=D+'/reopen_fx.png'); br.close()
