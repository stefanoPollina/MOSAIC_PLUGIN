# python3 make_cases_61.py > cases_61.json : DRUMS & VOICING (trial 61) for the parity check: CONDITIONS, the re-voiced skin (strokes,
# positions, re-hits, rolls, pressure), BACK, FUR, BRIGHT, ENHANCE on struck instruments, the drone flutes
import json, random
cases = []
drum = lambda **o: dict(dict(inst='framedrum', excite='strike', force=0.6, rate=0.5, octave=0, size=0.55, material=0.4, decay=0.5, position=0.35, damp=0, level=0.8, voices=6, hold='none'), **o)
HB = [[0.0107, 'on', 'a', 40, 120], [0.1, 'off', 'a'], [0.29, 'on', 'b', 40, 70], [0.35, 'off', 'b'], [0.9, 'on', 'c', 43, 110], [1.0, 'off', 'c'], [1.2, 'on', 'd', 40, 45], [1.25, 'off', 'd']]
for name, o in [('voiced', {}), ('bright', dict(bright=1)), ('heat0', dict(heat=0)), ('heat1', dict(heat=1)), ('wet0', dict(wet=0)), ('wet1', dict(wet=1)), ('wet1_heat', dict(wet=1, heat=0.85)),
                ('deer', dict(hide=0)), ('goat', dict(hide=0.2)), ('elk', dict(hide=0.6)), ('buffalo', dict(hide=1)), ('hide_mid', dict(hide=0.73)), ('fur', dict(fur=1)),
                ('brace', dict(back='brace')), ('lacing', dict(back='lacing', force=0.9)), ('rattle', dict(back='rattle')), ('centre', dict(position=0)), ('rim', dict(position=1)),
                ('felt', dict(mallet='felt')), ('wood', dict(mallet='wood')), ('hand', dict(mallet='hand')), ('beat', dict(beat=0.9)), ('damp_mute', dict(damp=0.8)),
                ('low808', dict(low='808', lowAmt=0.7)), ('lowkick', dict(low='kick', lowAmt=0.7)), ('lowsub', dict(low='sub', lowAmt=0.7, tail=0.8)), ('lowbass', dict(low='bass', lowAmt=0.6)),
                ('skin_pres', dict(skin=0.8, presence=0.3)), ('warmth', dict(warmth=0.7)), ('tail', dict(tail=0.9)), ('tail0', dict(tail=0))]:
    cases.append(dict(name=f'dv_{name}', params=drum(**o), secs=2.2, events=HB))
# fast journeying re-hits on one key (the mallet resting on a ringing skin), a held roll, a flam
cases.append(dict(name='dv_journey', params=drum(decay=0.38), secs=2.5, events=[[0.01 + k * 0.222, 'on', f'k{k}', 40, 120 if k % 4 == 0 else 60] for k in range(10)] + [[0.06 + k * 0.222, 'off', f'k{k}'] for k in range(10)]))
cases.append(dict(name='dv_roll', params=drum(hold='roll', holdT=0.15, rate=0.2), secs=2.5, events=[[0.01, 'on', 'a', 40, 100], [1.8, 'off', 'a']]))
cases.append(dict(name='dv_flam', params=drum(excite='flam'), secs=1.5, events=[[0.01, 'on', 'a', 40, 100], [0.2, 'off', 'a']]))
# pressure on a ringing skin (re-tunes), knobs moved while it rings
cases.append(dict(name='dv_pressure', params=drum(), secs=2, events=[[0.01, 'on', 'a', 40, 110]] + [[0.1 + k * 0.05, 'expr', dict(press=min(k, 30 - k) / 15)] for k in range(31)] + [[1.7, 'off', 'a']]))
cases.append(dict(name='dv_knobs', params=drum(), secs=2.2, events=[[0.01, 'on', 'a', 40, 110], [0.3, 'params', dict(heat=0.9)], [0.6, 'params', dict(wet=0.9, hide=1)], [0.9, 'params', dict(tail=0.8, skin=0.7)], [1.2, 'params', dict(fur=1, back='lacing')], [1.5, 'on', 'b', 40, 90], [1.9, 'off', 'a']]))
# ENHANCE on other struck instruments (LOW, BODY filters, TAIL), and BRIGHT on them (must not change them)
for inst, note in [('bowl', 60), ('gong', 48), ('handpan', 57), ('kalimba', 60), ('oceandrum', 60)]:
    cases.append(dict(name=f'dv_enh_{inst}', params=dict(inst=inst, excite='strike', force=0.55, low='808', lowAmt=0.6, skin=0.7, presence=0.6, warmth=0.4, tail=0.8, level=0.8, hold='none'), secs=2, events=[[0.01, 'on', 'a', note, 100], [0.5, 'on', 'b', note + 7, 80], [1.2, 'off', 'a'], [1.3, 'off', 'b']]))
# the drone flutes: a phrase over the drones, every drone setting, slurs, a second phrase after release
MEL = [[0.0107, 'on', 'm1', 69, 95], [0.6, 'on', 'm2', 72, 90], [0.65, 'off', 'm1'], [1.1, 'on', 'm3', 74, 92], [1.15, 'off', 'm2'], [1.8, 'off', 'm3'], [2.2, 'on', 'm4', 76, 85], [2.9, 'off', 'm4']]
fl = lambda inst, **o: dict(dict(inst=inst, excite='blow', force=0.5, air=0.45, vibrato=0.3, snap=1, level=0.8, voices=6), **o)
for inst in ['droneflute', 'tripleflute']:
    for d1, d2, lv in [('tonic', 'fifth', 0.7), ('oct', 'fifth', 0.85), ('fifth', 'off', 0.5), ('off', 'tonic', 1.2), ('tonic', 'oct', 0.7)]:
        cases.append(dict(name=f'dv_{inst}_{d1}_{d2}', params=fl(inst, drone1=d1, drone2=d2, droneLvl=lv, tonic=-1 if d1 != 'fifth' else 2), secs=3.3, events=MEL))
cases.append(dict(name='dv_drone_swell', params=fl('tripleflute', excite='swell', rate=0.4), secs=3.3, events=MEL + [[1.4, 'expr', dict(press=0.6)], [2.0, 'expr', dict(press=0)]]))
rnd = random.Random(61)
for k in range(20):
    o = {kk: round(rnd.random(), 3) for kk in ['heat', 'wet', 'hide', 'force', 'position', 'decay', 'material', 'skin', 'presence', 'warmth', 'tail', 'lowAmt', 'beat']}
    o.update(fur=rnd.randint(0, 1), back=rnd.choice(['none', 'brace', 'lacing', 'rattle']), low=rnd.choice(['off', '808', 'kick', 'sub', 'bass']), bright=int(rnd.random() < 0.2), mallet=rnd.choice(['auto', 'felt', 'wood', 'hand']))
    ev = []; t = 0.0
    for j in range(rnd.randint(2, 8)):
        t += rnd.random() * 0.4; nn = 40 + rnd.choice([0, 0, 3, 7]); ev.append([round(t, 5), 'on', f'k{j}', nn, rnd.randint(30, 127)]); ev.append([round(t + rnd.random() * 0.3, 5), 'off', f'k{j}'])
    for j in range(rnd.randint(0, 2)): ev.append([round(rnd.random() * 2.5, 5), 'params', {kk: round(rnd.random(), 3) for kk in rnd.sample(['heat', 'wet', 'hide', 'tail', 'skin', 'position'], 2)}])
    cases.append(dict(name=f'dv_rand{k:02d}', params=drum(**o), secs=3, events=sorted(ev, key=lambda e: e[0])))
print(json.dumps(cases))
