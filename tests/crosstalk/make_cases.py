# python3 make_cases.py outdir : CROSSTALK cases (trial 109) and their inputs (4 engines stereo + the voice's 4 lane channels, float32)
import json, sys, math, random, os
import numpy as np
out = sys.argv[1]; os.makedirs(out, exist_ok=True); SR = 48000
rnd = random.Random(109)
def engines(N, seed):
    r = np.random.default_rng(seed); t = np.arange(N) / SR; sig = []
    for k in range(4):
        f = [110, 220, 330, 55][k] * (1 + 0.01 * k); rate = [2, 3, 4, 1.5][k]
        env = (np.sin(2 * np.pi * rate * t + k) > 0.3).astype(np.float64) * np.exp(-((t * rate) % 1) * 6)
        x = 0.6 * env * np.sin(2 * np.pi * f * t) + 0.003 * r.standard_normal(N)
        sig += [x, x * 0.9]
    return [s.astype(np.float32) for s in sig]
def lanes(N, kind):
    L = [np.zeros(N, np.float32) for _ in range(4)]
    t = np.arange(N)
    if kind == 'pattern': L[0][:] = (0.5 + 0.5 * np.sin(2 * np.pi * 2 * t / SR)); L[1][:] = ((t // 6000) % 2) * 0.8
    if kind == 'marks':
        for k in range(2):
            step = 6000 if k == 0 else 4500
            for j, s0 in enumerate(range(100, N, step)):
                d = [1, 0.5, 0.25, 0.8][j % 4]
                if j % 5 == 3: continue
                L[k][s0] = 1 + d; L[2 + k][s0] = j % 16
    return L
SL = lambda **kw: dict(dict(on=True, by='sound', src='w', tgt='m', amt=-0.8, att=5, rel=180, thr=-30), **kw)
DY = lambda **kw: dict(dict(on=False), **kw)
cases = []
def add(name, x, kind='none', seq=None, secs=1.5, bpm=120):
    cases.append(dict(name=name, x=x, bpm=bpm, secs=secs, lanes=kind, seq=seq or []))
add('sound_duck', dict(s=[SL(), dict(on=False)], dyn=DY()))
add('sound_open', dict(s=[SL(src='w', tgt='f', amt=0.7, curve=[0, 0.1, 0.5, 1], curveMode='smooth'), SL(src='m', tgt='e', amt=-1, thr=-12, heard=False)], dyn=DY()))
add('sound_stepped', dict(s=[SL(curve=[0, 1, 0.2, 0.9, 0.1, 1], curveMode='stepped', att=0, rel=0), dict(on=False)], dyn=DY()))
add('pattern', dict(s=[SL(by='pattern', lane=2, tgt='w', thr=-40), SL(by='pattern', lane=3, tgt='e', amt=0.5)], dyn=DY()), kind='pattern')
add('dyn_duck', dict(s=[SL(), dict(on=False)], dyn=DY(on=True, mode='duck', follow='1', range=-24, att=2, hold=40, rel=220, knee=6, sync='1/8', mix=1)))
add('dyn_gate_b', dict(s=[SL(), SL(src='f', tgt='w')], dyn=DY(on=True, mode='gate', follow='b', range=-30, hold=0, sync='1/16', mix=0.7, shape=[1, 0.5, 0, 0.5, 1], shapeMode='stepped')))
add('dyn_swell', dict(s=[SL(), dict(on=False)], dyn=DY(on=True, mode='swell', follow='1', range=-9, knee=0, sync='1/4', shapeMode='straight')))
add('dyn_look', dict(s=[SL(tgt='e'), dict(on=False)], dyn=DY(on=True, follow='1', look=20)))
seq = []; t = 0.05; 
for j in range(40):
    seq.append([j % 16, round(t, 6), 0.125, j % 7 != 3, [1, 0.6, 0.3, 0.9][j % 4]]); t += 0.125 + (0.002 if j % 3 == 0 else 0)
add('steps_seq', dict(s=[SL(by='steps', stepSrc='seq', tgt='m', amt=-1), SL(by='steps', stepSrc='seq', tgt='e', amt=0.6, slen=2, stepMode='stepped', stepShape=[1, 0.5, 0.2, 0])], dyn=DY()), seq=seq, secs=4)
add('steps_seq_set', dict(s=[SL(by='steps', stepSrc='seq', tgt='w', amt=-0.9, depthMode='set', depths=[1, 0, 0.5, 0.25] * 4, slen=0.5), dict(on=False)], dyn=DY()), seq=seq, secs=4)
add('steps_seq_dyn', dict(s=[SL(by='steps', stepSrc='seq', tgt='m'), dict(on=False)], dyn=DY(on=True, follow='1', range=-36, look=10)), seq=seq, secs=4)
add('steps_lane', dict(s=[SL(by='steps', stepSrc='lane', lane=1, tgt='f', amt=-1), SL(by='steps', stepSrc='lane', lane=2, tgt='m', amt=1, depthMode='set', depths=[0.2, 1] * 8, stepMode='straight')], dyn=DY()), kind='marks', secs=3)
add('steps_seq_free', dict(s=[SL(by='steps', stepSrc='seq', tgt='m', amt=-1)], dyn=DY()), seq=[[j, 0.1 + j * 0.2, None, True, 1] for j in range(12)], secs=3)
for k in range(12):
    def rs():
        by = rnd.choice(['sound', 'pattern', 'steps'])
        return dict(on=rnd.random() < 0.9, by=by, src=rnd.choice('mwfe'), tgt=rnd.choice('mwfe'), lane=rnd.randint(0, 7), stepSrc=rnd.choice(['seq', 'lane']), amt=round(rnd.uniform(-1, 1), 3),
                    att=round(rnd.uniform(0, 40), 2), rel=round(rnd.uniform(0, 600), 1), thr=round(rnd.uniform(-60, 0), 1), heard=rnd.random() < 0.8,
                    curve=[round(rnd.random(), 3) for _ in range(rnd.choice([5, 9, 17]))], curveMode=rnd.choice(['straight', 'smooth', 'stepped']),
                    stepShape=[round(rnd.random(), 3) for _ in range(rnd.choice([9, 17, 33]))], stepMode=rnd.choice(['straight', 'smooth', 'stepped']),
                    slen=rnd.choice([0.5, 1, 2, 4]), depthMode=rnd.choice(['follow', 'set']), depths=[round(rnd.random(), 2) for _ in range(16)])
    dy = dict(on=rnd.random() < 0.5, mode=rnd.choice(['duck', 'gate', 'swell']), follow=rnd.choice(['1', '2', 'b']), range=round(rnd.uniform(-60, -1), 1), att=round(rnd.uniform(0.1, 20), 2),
              hold=round(rnd.uniform(0, 200)), rel=round(rnd.uniform(5, 800)), look=rnd.choice([0, 5, 20]), knee=round(rnd.uniform(0, 24), 1), sync=rnd.choice(['1/16', '1/8', '1/4', '1/2', '1/1']),
              mix=round(rnd.random(), 2), shape=[round(rnd.random(), 3) for _ in range(9)], shapeMode=rnd.choice(['straight', 'smooth', 'stepped']))
    add(f'rand{k:02d}', dict(s=[rs(), rs()], dyn=dy), kind=rnd.choice(['pattern', 'marks']), seq=seq, secs=4, bpm=rnd.choice([90, 120, 140]))
for i, c in enumerate(cases):
    N = int(round(c['secs'] * SR)); arrs = engines(N, i) + lanes(N, c['lanes'])
    np.stack(arrs).astype(np.float32).tofile(os.path.join(out, c['name'] + '.in.f32'))
json.dump(cases, open(os.path.join(out, 'cases.json'), 'w'))
print(len(cases), 'cases')
