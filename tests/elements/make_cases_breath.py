# python3 make_cases_breath.py > cases_breath.json : the breath instruments (trial 57) for the parity check
import json, random
I = ['naf', 'fujara', 'shakuhachi', 'didgeridoo', 'conch']; X = ['blow', 'swell', 'sigh', 'pulse', 'cascade', 'strike', 'roll', 'rub', 'breathe']; cases = []
NOTE = dict(naf=60, fujara=43, shakuhachi=62, didgeridoo=36, conch=55)
base = lambda i, x: dict(inst=i, excite=x, force=0.5, rate=0.5, octave=0, size=0.5, material=0.5, decay=0.5, position=0.55, damp=0, level=0.8, voices=6, air=0.5, overblow=0.5, vibrato=0.2, vowel=0.35, growl=0, snap=0, tonic=-1)
for i in I:
    n = NOTE[i]
    for x in X:   # every gesture, a slur and a release
        cases.append(dict(name=f'ba_{i}_{x}', params=base(i, x), secs=2.5, events=[[0.0107, 'on', 'a', n, 100], [0.9, 'on', 'b', n + 3, 80], [1.4, 'off', 'b'], [1.8, 'off', 'a']]))
    # overblowing with hysteresis: pressure up and down
    cases.append(dict(name=f'ba_{i}_overblow', params=dict(base(i, 'blow'), force=0.2), secs=3, events=[[0.01, 'on', 'a', n, 90]] + [[0.1 + k * 0.05, 'expr', dict(press=min(k, 40 - k) / 20)] for k in range(41)] + [[2.6, 'off', 'a']]))
    # bends: snap and half-holes / meri, and the knobs moved while it sounds
    cases.append(dict(name=f'ba_{i}_bend_snap', params=dict(base(i, 'blow'), snap=1, tonic=9), secs=2.5, events=[[0.01, 'on', 'a', n + 1, 100], [0.5, 'expr', dict(bend=0.5)], [0.9, 'expr', dict(bend=-1)], [1.3, 'expr', dict(bend=0)], [1.5, 'params', dict(vowel=0.9, growl=0.6, material=0.8, decay=0.2, octave=-1)], [2.0, 'off', 'a']]))
    cases.append(dict(name=f'ba_{i}_chord', params=dict(base(i, 'blow'), voices=2), secs=2.5, events=[[0.01 + k * 0.1, 'on', f'k{k}', n + 2 * k, 60 + 10 * k] for k in range(4)] + [[1.2 + k * 0.15, 'off', f'k{k}'] for k in (3, 1, 2, 0)]))
rnd = random.Random(57)
for k in range(30):
    i = rnd.choice(I); p = dict(base(i, rnd.choice(X)), **{kk: round(rnd.random(), 3) for kk in ['force', 'rate', 'material', 'decay', 'position', 'damp', 'air', 'overblow', 'vibrato', 'vowel', 'growl']})
    p.update(octave=rnd.randint(-2, 1), snap=rnd.randint(0, 1), tonic=rnd.randint(-1, 11), pressDepth=round(rnd.random() * 2, 3), bendDepth=round(rnd.random() * 2, 3), level=round(rnd.random() * 1.5, 3))
    ev = []; t = 0.0
    for j in range(rnd.randint(1, 6)):
        t += rnd.random() * 0.5; nn = NOTE[i] + rnd.randint(-7, 9); ev.append([round(t, 5), 'on', f'k{j}', nn, rnd.randint(1, 127)]); ev.append([round(t + rnd.random() * 1.5, 5), 'off', f'k{j}'])
    for j in range(rnd.randint(0, 4)): ev.append([round(rnd.random() * 2.5, 5), 'expr', dict(press=round(rnd.random(), 3), bend=round(rnd.random() * 2 - 1, 3))])
    for j in range(rnd.randint(0, 2)): ev.append([round(rnd.random() * 2.5, 5), 'params', {kk: round(rnd.random(), 3) for kk in rnd.sample(['material', 'decay', 'position', 'vowel', 'growl', 'air', 'vibrato'], 3)}])
    cases.append(dict(name=f'ba_rand{k:02d}', params=p, secs=3, events=sorted(ev, key=lambda e: e[0])))
# breath phrases (trial 59): read by the page's own parser (node), every library phrase on its instruments, syncs, tempo changes, silence between notes
import subprocess, os
PHR = json.loads(subprocess.run(['node', os.path.join(os.path.dirname(os.path.abspath(__file__)), 'phrase_cases.js')], capture_output=True, text=True, check=True).stdout)
for k, (inst, note, arr) in enumerate(PHR):
    mp = dict(base(inst, 'blow'), mouth=1, bpm=[120, 97, 140][k % 3], human=[0, 0.4, 1][k % 3], **arr)
    ev = [[0.0107, 'on', 'a', note, 100], [2.6, 'off', 'a']] if k % 2 == 0 else [[0.05, 'sync', 0], [0.4, 'on', 'a', note, 90], [1.6, 'params', dict(bpm=131)], [2.3, 'off', 'a'], [2.9, 'sync', 7], [3.0, 'on', 'b', note + 2, 110], [3.7, 'off', 'b']]
    cases.append(dict(name=f'bp_{k:02d}_{inst}', params=mp, secs=4, events=ev))
cases.append(dict(name='bp_off', params=dict(base('didgeridoo', 'pulse'), mouth=0, **PHR[0][2]), secs=2, events=[[0.01, 'on', 'a', 36, 100], [1.5, 'off', 'a']]))
# a breath instrument and a struck one in turn on the same engine
cases.append(dict(name='ba_switch', params=base('naf', 'blow'), secs=3, events=[[0.01, 'on', 'a', 60, 100], [0.6, 'params', dict(inst='bowl', excite='strike')], [0.7, 'on', 'b', 48, 100], [1.0, 'off', 'a'], [1.4, 'params', dict(inst='didgeridoo', excite='pulse')], [1.5, 'on', 'c', 36, 100], [2.5, 'off', 'c'], [2.6, 'off', 'b']]))
print(json.dumps(cases))
