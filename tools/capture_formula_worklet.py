"""python3 tools/capture_formula_worklet.py ui/mosaic.html out.js : the exact module source the page's Formula engine loads into its
AudioWorklet (the page assembles it at run time from its own functions and data), captured from Chrome. Feed it to tools/js2cpp.js."""
import sys, pathlib
from playwright.sync_api import sync_playwright
page = pathlib.Path(sys.argv[1]).resolve(); out = sys.argv[2]
with sync_playwright() as p:
    b = p.chromium.launch(args=['--autoplay-policy=no-user-gesture-required']); ctx = b.new_context(); pg = ctx.new_page()
    ctx.add_init_script("""(()=>{const add=AudioWorklet.prototype.addModule;window.__mods=[];AudioWorklet.prototype.addModule=async function(u,...o){try{const r=await fetch(u);window.__mods.push(await r.text())}catch(e){}return add.call(this,u,...o)}})()""")
    pg.goto(page.as_uri()); pg.wait_for_timeout(4000)
    pg.evaluate("document.querySelectorAll('.overlay').forEach(o=>o.remove())"); pg.mouse.click(300, 40)
    pg.keyboard.down('a'); pg.wait_for_timeout(800); pg.keyboard.up('a')
    pg.evaluate("MosaicFormula.setEngine(true)"); pg.wait_for_timeout(2500)
    mods = [m for m in pg.evaluate("window.__mods") if "registerProcessor('formula-lab'" in m]
    if not mods: sys.exit('formula-lab module not captured')
    pathlib.Path(out).write_text(mods[-1], encoding='utf-8'); print(out, len(mods[-1]), 'chars')
    b.close()
