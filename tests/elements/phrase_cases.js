// node phrase_cases.js : every library phrase (and a few extra), read by the page's parser, for make_cases_breath.py
const { RECore } = require(require('path').join(__dirname, '../../tools/elements-dsp.js'));
const L = [['Tuh - kuh - WEE | Duh - guh - BAH* | Tuh - KAH! - duh | WOO - rrr - GOH*', 'beats', 3], ['WOO ~~~ ooh | WAH ~~~ EE | WOH ~~~ GOH* | rrr ~~~ UUU', 'beats', 3],
  ['Dith - dhu - GOH* | Dith - dhu - WEE | Dith - dhu - KAH! | rrr - WAH - BUH*', 'beats', 3], ['duh - kuh - tuh - kuh | BAH* - kuh - tuh - WEE | duh - kuh - tuh - kuh | BAH* - KAH! - tuh - guh', 'beats', 4],
  ['Tuh - kuh - WEE | Duh - BAH* | Duh - KAH!', 'steps', 2], ['WOO(root) ~~~ WOO(+m3) | WOO(+4th) ~~~ WOO(+5th) | WAH(+m7) ~~~ WEE(+8ve) | RRR(+5th) - GOH*(root)', 'beats', 3],
  ['duh - kuh - WEE(hi-Q) - duh | GOH* - kuh - YOH(hi-Q) - kuh | duh - KAH! - WEE(hi-Q) - guh | BAH* - rrr - WOO - kuh', 'beats', 4],
  ['WOO ~~~ WAH ~~~ WEE!(bend up) ~~~ WEE!(hold) | YOH!(bend down) ~~~ RRR ~~~ BUH* ~~~ ~~~', 'steps', 2],
  ['BAH* - BAH* - GOH* - GOH* | BAH* - GOH* - BAH* - GOH* | KAH! - KAH! - KAH! - KAH! | RRR(max) - RRR(max) - BUH* - [Silence]', 'beats', 4],
  ['BUH* ~~~ RRR(FM) | KAH! - tuh - WEE(bend up) - guh | WOO ~~~ YOH(FM) | BUK* - KAH! - RRR - [Silence]', 'beats', 4],
  ['BAH* - kuh(40%) - guh(40%) - WEE | kuh(40%) - guh(40%) - GOH* - kuh(40%) | guh(40%) - KAH! - kuh(40%) - guh(40%) | BUK* - kuh(40%) - tuh(45%) - guh(40%)', 'beats', 4],
  ['Tuh - kuh - tuh - kuh | Tuh - kuh - tuh - kuh | Tuh - kuh - TUH | ~', 'beats', 4], ['rrr ~ | Tuh tuh | rrr - Tuh | TOO!', 'beats', 2], ['Too ~ | HOO ~ | Tuh tuh | HOO(+5th) ~', 'beats', 2]];
const INST = [['didgeridoo', 36], ['naf', 60], ['fujara', 43], ['shakuhachi', 62], ['conch', 55]], out = [];
L.forEach(([t, m, d], k) => { const [inst, note] = INST[k % INST.length], r = RECore.parsePhrase(t, m, d);
  out.push([inst, note, { mPos: r.pos, mDur: r.dur, mCode: r.code, mVel: r.vel, mGl: r.gl, mVox: r.vox, mBend: r.bend, mCycle: r.cycle }]); });
console.log(JSON.stringify(out));
