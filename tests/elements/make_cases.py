# python3 make_cases.py > cases.json : every instrument x excite, plus chords, stealing, extremes of every control and random sets
import json, random
I = ['bowl', 'gong', 'framedrum', 'oceandrum', 'rainstick', 'handpan', 'kalimba', 'chimes', 'tingsha']; X = ['strike', 'rub', 'breathe']; cases = []
base = lambda i, x: dict(inst=i, excite=x, force=0.5, size=0.5, material=0.6, decay=0.5, level=0.8, voices=6)
for i in I:
    for x in X:
        cases.append(dict(name=f'{i}_{x}', params=base(i, x), secs=3, events=[[0.0107, 'on', 'a', 36, 100], [0.4003, 'on', 'b', 43, 80], [1.2, 'off', 'a'], [1.5, 'off', 'b']]))
    cases.append(dict(name=f'{i}_chord_steal', params=dict(base(i, 'strike'), voices=2), secs=3, events=[[0.01 + k * 0.05, 'on', f'n{k}', 30 + 4 * k, 60 + 8 * k] for k in range(6)] + [[2, 'off', f'n{k}'] for k in range(6)]))
    for ext in [dict(force=0, size=0, material=0, decay=0), dict(force=1, size=1, material=1, decay=1, level=1.5)]:
        cases.append(dict(name=f'{i}_ext{int(ext["force"])}', params=dict(base(i, 'strike'), **ext), secs=2.5, events=[[0.02, 'on', 'a', 24, 127], [0.03, 'on', 'b', 60, 1], [0.7, 'on', 'a2', 24, 64], [1.5, 'off', 'a'], [1.6, 'off', 'b']]))
rnd = random.Random(5)
for k in range(40):
    p = dict(inst=rnd.choice(I), excite=rnd.choice(X), force=round(rnd.random(), 3), size=round(rnd.random(), 3), material=round(rnd.random(), 3), decay=round(rnd.random(), 3), level=round(rnd.random() * 1.5, 3), voices=rnd.randint(1, 8))
    ev = []; t = 0.0
    for j in range(rnd.randint(1, 10)):
        t += rnd.random() * 0.3; n = rnd.randint(24, 72); ev.append([round(t, 5), 'on', f'k{j}', n, rnd.randint(1, 127)]); ev.append([round(t + rnd.random() * 1.2, 5), 'off', f'k{j}'])
    cases.append(dict(name=f'rand{k:02d}', params=p, secs=3, events=sorted(ev, key=lambda e: e[0])))
print(json.dumps(cases))
