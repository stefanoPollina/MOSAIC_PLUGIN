# python3 compare.py dir : the C++ gains against the page's, per case
import json, sys, numpy as np
d = sys.argv[1]; cases = json.load(open(d + '/cases.json')); same = 0; worst = 0
for c in cases:
    a = np.fromfile(f"{d}/{c['name']}.js.f32", np.float32); b = np.fromfile(f"{d}/{c['name']}.c.f32", np.float32)
    m = float(np.abs(a - b).max()); act = float(np.abs(a).max()); same += m == 0; worst = max(worst, m)
    print(f"  {c['name']:18s} moves {act:.3f}  max difference {m:.3g}")
print(f"{len(cases)} cases: {same} identical, worst difference {worst:.3g}")
