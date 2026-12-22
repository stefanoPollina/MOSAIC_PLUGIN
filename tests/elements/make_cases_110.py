# python3 make_cases_110.py > cases_110.json : Resonant trials 83-89 (lip fixes, HUMAN groove, TRACT, the CHAMBER controls, LANES + PULSE GATE + DUO, MACROS, TONGUE ON THE PHRASE)
import json, random, subprocess, os
PHR = json.loads(subprocess.run(['node', os.path.join(os.path.dirname(os.path.abspath(__file__)), 'phrase_cases.js')], capture_output=True, text=True, check=True).stdout)
base = lambda i, x: dict(inst=i, excite=x, force=0.5, rate=0.5, octave=0, size=0.5, material=0.5, decay=0.5, position=0.55, damp=0, level=0.8, voices=6, air=0.5, overblow=0.5, vibrato=0.2, vowel=0.35, growl=0, snap=0, tonic=-1)
LIP = [(i, n, a) for (i, n, a) in PHR if i in ('didgeridoo', 'conch')]
cases = []
held = lambda n, t1=2.6: [[0.0107, 'on', 'a', n, 100], [t1, 'off', 'a']]
# TRACT: vowels, phrases, every chamber control on and off the tube
for v in (0, 0.3, 0.55, 0.8, 1):
    cases.append(dict(name=f'tr_vowel{v}', params=dict(base('didgeridoo', 'pulse'), tract=1, vowel=v), secs=2.5, events=held(36, 2.0)))
for k, (inst, n, arr) in enumerate(LIP[:8]):
    for tr in (0, 1):
        p = dict(base(inst, ['blow', 'pulse'][k % 2]), mouth=1, bpm=[120, 97, 140][k % 3], human=[0, 0.5, 1][k % 3], tract=tr, **arr)
        cases.append(dict(name=f'tr_phr{k}_{tr}_{inst}', params=p, secs=4, events=held(n, 3.5)))
CH = dict(tension=[0, 1], tongue=[0, 0.8, 1], glottis=[0, 0.3, 0.9], cheek=[0, 1], flare=[0.5, 1], glue=[0.4, 1], vInt=[1, 3])
for key, vals in CH.items():
    for val in vals:
        for tr in (0, 1):
            p = dict(base('didgeridoo', 'pulse'), tract=tr, **{key: val})
            if key == 'flare': p.update(overblow=0, force=0.9)
            if key == 'vInt': p.update(growl=0.5)
            ev = held(36, 2.0) if key != 'flare' else [[0.01, 'on', 'a', 36, 127]] + [[0.1 + j * 0.05, 'expr', dict(press=min(j, 30 - j) / 15)] for j in range(31)] + [[2.0, 'off', 'a']]
            cases.append(dict(name=f'ch_{key}{val}_{tr}', params=p, secs=2.5, events=ev))
# tongue on the phrase (trial 89), cheek on the phrase, the breath-rest rule (breaths close together), human groove
for k, (inst, n, arr) in enumerate(LIP[:6]):
    p = dict(base(inst, 'pulse'), mouth=1, bpm=132, human=0.7, tongue=[0.1, 0.9][k % 2], cheek=[0.2, 1][k % 2], glottis=0.8, **arr)
    cases.append(dict(name=f'tp_{k}_{inst}', params=p, secs=4, events=held(n, 3.5)))
    cases.append(dict(name=f'tp_fast{k}_{inst}', params=dict(p, bpm=200, mCycle=1, human=0.3), secs=4, events=held(n, 3.5)))
# LANES (trial 87): lane values on every control, the PULSE GATE (depth, FEEL, MOUTH), the PULSE macro
LM = [[0.3, 0, 0, 0, 0, 0, 0], [0, 0.4, 0, 0, 0, 0, 0], [0, 0, -0.3, 0.5, 0, 0, 0], [0, 0, 0, 0, 0.35, -0.3, 0.4], [-0.2, 0.2, 0.2, 0.2, -0.2, 0.2, -0.2]]
for k, m in enumerate(LM):
    for tr in (0, 1):
        cases.append(dict(name=f'ln_m{k}_{tr}', params=dict(base('didgeridoo', 'pulse'), tract=tr), secs=2.5, events=[[0.0, 'lanes', dict(m=m, gd=0, gp=12000)], [0.0107, 'on', 'a', 36, 100], [1.2, 'lanes', dict(m=[x * -1 for x in m], gd=0, gp=12000)], [2.0, 'off', 'a']]))
for k, (gd, gp, fe, pm, mp) in enumerate([(1, 12000, 0, 0, 0.5), (0.6, 6000, 0.5, 0, 0.5), (1, 9000, 1, 0.8, 0.5), (0.8, 4800, 0.3, 1, 0.9), (1, 7000, 0.7, 0.5, 0.2), (0.5, 3000, 0, 0.6, 0.5)]):
    for inst, n in (('didgeridoo', 36), ('naf', 60)):
        p = dict(base(inst, 'blow'), pgFeel=fe, pgMouth=pm, mPulse=mp)
        cases.append(dict(name=f'pg{k}_{inst}', params=p, secs=3, events=[[0.0, 'lanes', dict(m=[0] * 7, gd=gd, gp=gp)], [0.0107, 'on', 'a', n, 100], [2.0, 'off', 'a'], [2.4, 'lanes', dict(m=[0] * 7, gd=0, gp=gp)]]))
# DUO: two legato lines from layers A and B
for inst, n in (('didgeridoo', 36), ('naf', 60), ('conch', 55)):
    for duo in (0, 1):
        ev = [[0.0, 'line', 0], [0.01, 'on', 'a1', n, 100], [0.2, 'line', 1], [0.21, 'on', 'b1', n + 7, 90], [0.6, 'line', 0], [0.61, 'on', 'a2', n + 2, 100], [0.9, 'line', 1], [0.91, 'on', 'b2', n + 5, 80],
              [1.2, 'off', 'a2'], [1.4, 'off', 'b2'], [1.7, 'off', 'a1'], [1.9, 'off', 'b1']]
        cases.append(dict(name=f'duo{duo}_{inst}', params=dict(base(inst, 'blow'), duo=duo), secs=2.5, events=ev))
# MACROS (trial 88)
for key in ('mFeel', 'mChamber', 'mBreath', 'mVoice'):
    for val in (0, 1):
        k = 2
        p = dict(base('didgeridoo', 'pulse'), mouth=1, bpm=120, human=0.4, tract=1, pgMouth=0.3, **LIP[k][2], **{key: val})
        cases.append(dict(name=f'mc_{key}{val}', params=p, secs=3, events=[[0.0, 'lanes', dict(m=[0] * 7, gd=0.7, gp=6000)], [0.0107, 'on', 'a', 36, 100], [2.5, 'off', 'a']]))
# random sets over everything new
rnd = random.Random(110)
for k in range(24):
    inst, n, arr = rnd.choice(LIP + [('naf', 60, {}), ('didgeridoo', 36, {})])
    p = dict(base(inst, rnd.choice(['blow', 'pulse', 'swell', 'sigh'])), **{kk: round(rnd.random(), 3) for kk in ['force', 'material', 'decay', 'position', 'air', 'overblow', 'vowel', 'growl', 'tension', 'tongue', 'glottis', 'cheek', 'flare', 'glue', 'pgMouth', 'pgFeel', 'mPulse', 'mFeel', 'mChamber', 'mBreath', 'mVoice']})
    p.update(tract=rnd.randint(0, 1), vInt=rnd.randint(0, 3), duo=rnd.randint(0, 1), human=round(rnd.random(), 3))
    if arr and rnd.random() < 0.7: p.update(mouth=1, bpm=rnd.choice([90, 120, 150]), **arr)
    ev = [[0.0, 'lanes', dict(m=[round(rnd.random() * 0.6 - 0.3, 3) for _ in range(7)], gd=round(rnd.random(), 3), gp=rnd.choice([3000, 6000, 9600]))]] if rnd.random() < 0.6 else []
    t = 0.0
    for j in range(rnd.randint(1, 4)):
        t += rnd.random() * 0.6; ev.append([round(t, 5), 'line', rnd.randint(0, 1)]); ev.append([round(t + 0.001, 5), 'on', f'k{j}', n + rnd.randint(-5, 7), rnd.randint(30, 127)]); ev.append([round(t + 0.3 + rnd.random() * 1.5, 5), 'off', f'k{j}'])
    for j in range(rnd.randint(0, 2)): ev.append([round(rnd.random() * 2.5, 5), 'params', {kk: round(rnd.random(), 3) for kk in rnd.sample(['tension', 'tongue', 'glottis', 'cheek', 'glue', 'vowel', 'mChamber', 'mVoice'], 3)}])
    cases.append(dict(name=f'r110_{k:02d}', params=p, secs=3.2, events=sorted(ev, key=lambda e: e[0])))
print(json.dumps(cases))
