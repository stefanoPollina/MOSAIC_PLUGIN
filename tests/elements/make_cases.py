# python3 make_cases.py > cases.json : every instrument x excite, plus chords, stealing, extremes of every control and random sets
import json, random
I = ['bowl', 'gong', 'framedrum', 'oceandrum', 'rainstick', 'handpan', 'kalimba', 'chimes', 'tingsha']; X = ['strike', 'flam', 'roll', 'rub', 'scrape', 'breathe']; cases = []
base = lambda i, x: dict(inst=i, excite=x, mallet='auto', force=0.5, rate=0.5, octave=0, size=0.5, material=0.6, decay=0.5, position=0.5, damp=0, beat=0.5, water=0, level=0.8, voices=6)
for i in I:
    for x in X:
        cases.append(dict(name=f'{i}_{x}', params=base(i, x), secs=3, events=[[0.0107, 'on', 'a', 36, 100], [0.4003, 'on', 'b', 43, 80], [1.2, 'off', 'a'], [1.5, 'off', 'b']]))
    cases.append(dict(name=f'{i}_chord_steal', params=dict(base(i, 'strike'), voices=2), secs=3, events=[[0.01 + k * 0.05, 'on', f'n{k}', 30 + 4 * k, 60 + 8 * k] for k in range(6)] + [[2, 'off', f'n{k}'] for k in range(6)]))
    for ext in [dict(force=0, size=0, material=0, decay=0), dict(force=1, size=1, material=1, decay=1, level=1.5)]:
        cases.append(dict(name=f'{i}_ext{int(ext["force"])}', params=dict(base(i, 'strike'), **ext), secs=2.5, events=[[0.02, 'on', 'a', 24, 127], [0.03, 'on', 'b', 60, 1], [0.7, 'on', 'a2', 24, 64], [1.5, 'off', 'a'], [1.6, 'off', 'b']]))
rnd = random.Random(5)
for k in range(40):
    p = dict(inst=rnd.choice(I), excite=rnd.choice(X), mallet=rnd.choice(['auto', 'felt', 'rubber', 'wood', 'hand', 'finger']), force=round(rnd.random(), 3), rate=round(rnd.random(), 3),
             octave=rnd.randint(-3, 2), size=round(rnd.random(), 3), material=round(rnd.random(), 3), decay=round(rnd.random(), 3), position=round(rnd.random(), 3),
             damp=round(rnd.random(), 3), beat=round(rnd.random(), 3), water=round(rnd.random() * rnd.choice([0, 1]), 3), level=round(rnd.random() * 1.5, 3), voices=rnd.randint(1, 8))
    ev = []; t = 0.0
    for j in range(rnd.randint(1, 10)):
        t += rnd.random() * 0.3; n = rnd.randint(24, 72); ev.append([round(t, 5), 'on', f'k{j}', n, rnd.randint(1, 127)]); ev.append([round(t + rnd.random() * 1.2, 5), 'off', f'k{j}'])
    # knobs moved while it sounds (as SEQ automation does)
    for j in range(rnd.randint(0, 3)):
        ev.append([round(rnd.random() * 2.5, 5), 'params', {kk: (round(rnd.random(), 3) if kk != 'octave' else rnd.randint(-3, 2)) for kk in rnd.sample(['force', 'rate', 'octave', 'size', 'material', 'decay', 'position', 'damp', 'beat', 'water'], 3)}])
    cases.append(dict(name=f'rand{k:02d}', params=p, secs=3, events=sorted(ev, key=lambda e: e[0])))
for i in I:   # every body control moved on a ringing note
    cases.append(dict(name=f'{i}_live', params=dict(base(i, 'strike'), water=0.6), secs=3, events=[[0.01, 'on', 'a', 40, 110], [0.5, 'params', dict(size=0.2, octave=-1)], [1.0, 'params', dict(material=0.9, decay=0.8, position=0.9)], [1.5, 'off', 'a'], [1.6, 'params', dict(damp=0.8, beat=1.0, water=0)]]))
    for m in ['felt', 'wood', 'hand']:
        cases.append(dict(name=f'{i}_{m}', params=dict(base(i, 'strike'), mallet=m), secs=1.5, events=[[0.01, 'on', 'a', 36, 100], [1, 'off', 'a']]))
# expressive play: every HOLD gesture on every instrument, quick repeats (roll) and slow ones, pressure and bend moving while it sounds
for i in I:
    for hd in ['none', 'roll', 'rub', 'scrape', 'breathe']:
        cases.append(dict(name=f'{i}_hold_{hd}', params=dict(base(i, 'strike'), hold=hd), secs=3, events=[[0.01, 'on', 'a', 40, 100], [0.3, 'on', 'b', 47, 70], [2.2, 'off', 'a'], [2.4, 'off', 'b']]))
    cases.append(dict(name=f'{i}_repeat', params=dict(base(i, 'flam'), hold='none'), secs=3, events=[[0.01, 'on', 'a', 40, 100], [0.15, 'on', 'a2', 40, 90], [0.9, 'on', 'a3', 40, 80], [2.0, 'off', 'a'], [2.0, 'off', 'a2'], [2.1, 'off', 'a3']]))
    cases.append(dict(name=f'{i}_expr', params=dict(base(i, 'rub')), secs=3, events=[[0.0, 'expr', dict(press=0.2, bend=-0.5)], [0.01, 'on', 'a', 40, 100], [0.8, 'expr', dict(press=1)], [1.2, 'expr', dict(bend=0.8)], [1.3, 'on', 'b', 52, 90], [2.0, 'expr', dict(press=0, bend=0)], [2.3, 'off', 'a'], [2.4, 'off', 'b']]))
# TONE: cutoff and resonance, fixed and swept while notes ring
for i in ['bowl', 'framedrum', 'rainstick', 'tingsha']:
    cases.append(dict(name=f'{i}_tone', params=dict(base(i, 'strike'), cutoff=0.35, reso=0.7), secs=2, events=[[0.01, 'on', 'a', 45, 110], [0.6, 'params', dict(cutoff=0.8, reso=0.2)], [1.0, 'params', dict(cutoff=1, reso=0)], [1.2, 'on', 'b', 52, 90], [1.8, 'off', 'a'], [1.9, 'off', 'b']]))
# HOLD TIME, ROLL WINDOW, PRESSURE and BEND DEPTH away from their defaults
for i in ['bowl', 'gong', 'framedrum', 'rainstick']:
    cases.append(dict(name=f'{i}_playing_knobs', params=dict(base(i, 'strike'), holdT=0.2, repeatT=0.4, pressDepth=1.8, bendDepth=1.6), secs=3, events=[[0.0, 'expr', dict(press=0.5, bend=0.6)], [0.01, 'on', 'a', 40, 100], [0.3, 'on', 'a2', 40, 90], [1.0, 'params', dict(pressDepth=0.3, bendDepth=0.2)], [1.5, 'on', 'b', 47, 80], [2.4, 'off', 'a'], [2.4, 'off', 'a2'], [2.6, 'off', 'b']]))
cases.append(dict(name='repeat_off', params=dict(base('framedrum', 'strike'), repeat=0, hold='auto'), secs=2, events=[[0.01, 'on', 'a', 40, 100], [0.1, 'on', 'b', 40, 100], [1.5, 'off', 'a'], [1.5, 'off', 'b']]))
print(json.dumps(cases))
