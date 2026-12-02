// stand-in page for compare_wt.py: loads the page's fourier-module, then its wt-json core (as the page does), so the JS side knows every engine
// node wt_dump.js wtcore_page.js ... with MZ_PAGE=path/to/ui/mosaic.html
const fs = require('fs'); const html = fs.readFileSync(process.env.MZ_PAGE || require('path').join(__dirname, '../ui/mosaic.html'), 'utf8');
globalThis.window = globalThis;
globalThis.document = { getElementById: () => null, querySelector: () => null, querySelectorAll: () => [], addEventListener() {}, createElement: () => ({ style: {}, appendChild() {}, setAttribute() {}, addEventListener() {} }) };
const pick = (re) => { const m = html.match(re); if (!m) throw new Error('script not found: ' + re); return m[1]; };
new Function(pick(/<script id="fourier-module">([\s\S]*?)<\/script>/))();
const core = [...html.matchAll(/<script(?:\s[^>]*)?>([\s\S]*?)<\/script>/g)].map((x) => x[1]).find((b) => b.trimStart().startsWith('/* wt-json core'));
new Function(core)();
