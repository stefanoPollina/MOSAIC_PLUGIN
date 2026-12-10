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
# the didgeridoo's rhythmic mouth (trial 58): every built-in pattern, SEQ syncs, tempo and LEN changes, silence between notes
MC = lambda v, s=0, a=0: v + 6 * s + 24 * a
PATS = dict(wah=(2, 4, [MC(1), MC(3), MC(1), MC(3)]), ooeeah=(4, 8, [MC(1), 0, MC(5), 0, MC(3), 0, MC(5), 0]), diddly=(4, 8, [MC(1, 0, 1), MC(0, 0, 1), 0, MC(0, 0, 1), MC(3, 0, 1), 0, MC(0, 0, 1), 0]),
            dingo=(4, 16, [MC(1, 3), 0, 0, 0, 0, 0, MC(0, 0, 1), 0, MC(3), 0, MC(0, 0, 1), 0, MC(1, 0, 2), 0, 0, 0]), kook=(4, 8, [MC(5, 1), 0, MC(3, 2), 0, MC(5, 1), MC(5, 1), MC(3, 2), 0]),
            gallop=(3, 6, [MC(1, 0, 2), MC(0, 0, 1), MC(0, 0, 1), MC(3, 0, 2), MC(0, 0, 1), MC(0, 0, 1)]))
for k, (dv, ln, pt) in PATS.items():
    mp = dict(base('didgeridoo', 'blow'), mouth=1, mDiv=dv, mLen=ln, mPat=(pt + [0] * 16)[:16], bpm=120)
    cases.append(dict(name=f'bm_{k}', params=mp, secs=3, events=[[0.0107, 'on', 'a', 36, 100], [2.2, 'off', 'a']]))
    cases.append(dict(name=f'bm_{k}_sync', params=dict(mp, bpm=97), secs=4, events=[[0.05, 'sync', 0], [0.4, 'on', 'a', 38, 90], [0.05 + 60 / 97 * 2, 'sync', 2], [1.6, 'params', dict(bpm=130, mLen=max(1, ln - 2))], [2.3, 'off', 'a'], [2.9, 'sync', 7], [3.0, 'on', 'b', 36, 110], [3.8, 'off', 'b']]))
cases.append(dict(name='bm_off_pattern', params=dict(base('didgeridoo', 'pulse'), mouth=0, mPat=[71] * 16, mDiv=6), secs=2, events=[[0.01, 'on', 'a', 36, 100], [1.5, 'off', 'a']]))
cases.append(dict(name='bm_growl_bend', params=dict(base('didgeridoo', 'swell'), mouth=1, mDiv=4, mLen=16, mPat=[MC(i % 6, i % 4, i % 3) for i in range(16)], growl=0.4, vowel=0.8), secs=3, events=[[0.01, 'on', 'a', 31, 100], [0.8, 'expr', dict(press=1)], [1.5, 'expr', dict(press=0, bend=0.4)], [2.4, 'off', 'a']]))
# a breath instrument and a struck one in turn on the same engine
cases.append(dict(name='ba_switch', params=base('naf', 'blow'), secs=3, events=[[0.01, 'on', 'a', 60, 100], [0.6, 'params', dict(inst='bowl', excite='strike')], [0.7, 'on', 'b', 48, 100], [1.0, 'off', 'a'], [1.4, 'params', dict(inst='didgeridoo', excite='pulse')], [1.5, 'on', 'c', 36, 100], [2.5, 'off', 'c'], [2.6, 'off', 'b']]))
print(json.dumps(cases))
