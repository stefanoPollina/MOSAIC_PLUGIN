(() => {
  const ls = {}; const out = window.__OUT = { events: [] };
  const init = JSON.parse(sessionStorage.getItem('__init') || '{}');
  window.__JUCE__ = { initialisationData: init, backend: {
    addEventListener(n, f) { (ls[n] = ls[n] || []).push(f); },
    emitEvent(n, d) { out.events.push(n); if (n === 'msg') (d.list || []).forEach((m) => { if (m && m.type === 'state') out.lastState = m; }); if (n === 'ui') out.ui = d.state; if (n === 'view') out.view = d.view; } } };
  window.__fire = (n, d) => (ls[n] || []).forEach((f) => f(d));
  const t0 = performance.now();
  setInterval(() => { const t = (performance.now() - t0) / 1000; window.__fire('clock', { t, sr: 48000, offline: false });
    window.__fire('pump', { now: t, until: t + 0.1, params: [] }); }, 16);
})();
