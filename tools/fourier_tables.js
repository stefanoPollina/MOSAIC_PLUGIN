// node tools/fourier_tables.js page.html : prints the Fourier tables the page adds to WAVE's bank at load (Harmonic Draw with its
// default harmonics, then one table per recipe and shape), by running the page's own fourier-module with a stand-in for the page.
const fs = require('fs');
const html = fs.readFileSync(process.argv[2], 'utf8');
const m = html.match(/<script id="fourier-module">([\s\S]*?)<\/script>/);
if (!m) { console.error('fourier-module not found'); process.exit(1); }
globalThis.window = globalThis;
globalThis.document = { getElementById: () => null, querySelector: () => null, querySelectorAll: () => [], addEventListener() {}, createElement: () => ({ style: {}, appendChild() {}, setAttribute() {}, addEventListener() {} }) };
new Function(m[1])();
const FM = globalThis.FourierModule;
if (!FM || typeof FM.tables !== 'function') { console.error('FourierModule.tables missing'); process.exit(1); }
Object.assign(globalThis, { __WT_STARTERS_STATES: [], __WT_STARTERS_DEST: {}, __WT_STARTER_NAMES: new Set() });
const BANKJSON = { tables: [] };
FM.tables({ getS: () => ({}), BANKJSON, bank: { byId: {} }, starterCfg: () => ({ cfg: {}, dest: 'Signature' }), starters: [], starterByName: new Map(), D: {}, key: (s) => s });
process.stdout.write(JSON.stringify(BANKJSON.tables), () => process.exit(0));
