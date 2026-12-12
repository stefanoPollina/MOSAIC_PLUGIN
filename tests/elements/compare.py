# python3 compare.py cases.json js_dir c_dir
import json, sys, numpy as np
cases = json.load(open(sys.argv[1])); worst = 0; exact = 0; rows = []
for c in cases:
    a = np.fromfile(f"{sys.argv[2]}/{c['name']}.f32", np.float32); b = np.fromfile(f"{sys.argv[3]}/{c['name']}.f32", np.float32)
    d = float(np.abs(a.astype(np.float64) - b).max()); pk = float(np.abs(a).max()); worst = max(worst, d); exact += d == 0
    rows.append((d, c['name'], pk))
for d, n, pk in sorted(rows, reverse=True)[:6]: print(f'  {n:24s} peak {pk:.3f}  max difference {d:.3g}')
print(f'{len(cases)} cases: {exact} bit-identical, worst difference {worst:.3g}' + (f' ({20*np.log10(worst):.0f} dB)' if worst > 0 else ''))
sys.exit(0 if worst < 1e-5 else 1)
