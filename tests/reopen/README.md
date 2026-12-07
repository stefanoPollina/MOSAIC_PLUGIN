# Window close / reopen tests

A DAW destroys the plugin window when it is closed; the page is rebuilt when it opens again. `fakejuce.js` stands in for
the plugin (JUCE's backend, the clock and pump) so the built page runs in Chrome as it does in the window.

- `python3 run.py ../../ui/index.html` : change the page, layer, octave and scroll, close, reopen with the state and view the
  plugin kept. The reopened window must show the same view, and the start screen never.
- `edge.py` (copy the old and new `ui/index.html` here as `old.html` / `new.html`): the START button present but not visible,
  as in a window the DAW builds before showing it (the old bridge stays at "Audio off"; the new one starts), and the scroll
  position of a long page.
