import numpy as np, sys, json, os
cases=json.load(open(sys.argv[1])); a=sys.argv[2]; b=sys.argv[3]; ok=0; rows=[]
for c in cases:
    n=c['name']; j=np.fromfile(f'{a}/{n}.f32',dtype=np.float32); k=np.fromfile(f'{b}/{n}.f32',dtype=np.float32)
    if len(j)!=len(k): print(n,'LENGTH',len(j),len(k)); continue
    pj=np.abs(j).max(); err=((j-k)**2).sum(); sig=(j**2).sum()
    snr=10*np.log10(sig/max(err,1e-30)) if sig>0 else (999 if err==0 else -999)
    md=np.abs(j-k).max(); good=snr>60 or (pj<1e-6 and np.abs(k).max()<1e-6); ok+=good
    # first divergence sample
    d=np.where(np.abs(j-k)>1e-4*max(pj,1e-9))[0]; first=int(d[0])//2 if len(d) else -1
    rows.append((n,good,snr,md,pj,float(np.abs(k).max()),first))
for n,g,s,md,pj,pk,first in rows: print(f"{'ok  ' if g else 'DIFF'} {n:10} SNR {s:7.1f} dB  maxdiff {md:.2e}  peak js {pj:.3f} c {pk:.3f}  first>1e-4 @ {first}")
print(f"{ok}/{len(cases)} over 60 dB")
