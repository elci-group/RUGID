import numpy as np, json,hashlib
from pathlib import Path
f=Path('GRF_F_V_PRO_left.csv');sha=hashlib.sha256(f.read_bytes()).hexdigest();md5=hashlib.md5(f.read_bytes()).hexdigest()
assert md5=='0a903ae8e5015bea687709549f66188c'
a=np.genfromtxt(f,delimiter=',',skip_header=1);assert a.shape==(8819,105)
v=a[:,4:];assert np.isfinite(v).all() and np.min(v)>0
groups={}
for row in a:
 key=tuple(int(x) for x in row[:2]);groups.setdefault(key,[]).append(row[4:])
# Each dataset/subject-key contributes equally regardless of repeated trials. No individual rows exported.
keys=sorted(groups);m=np.array([np.mean(np.array(groups[k])/np.mean(groups[k],axis=1)[:,None],axis=0) for k in keys])
test=np.array([int(hashlib.sha256(f'{a}:{b}'.encode()).hexdigest()[:8],16)%5==0 for a,b in keys]);assert test.any()
fit=m[~test].mean(0);held=m[test];allmean=m.mean(0)
def sav(x): return [round(float(v),8) for v in x]
out=dict(source_doi='10.6084/m9.figshare.14095839.v1',paper='10.1038/s41597-021-01014-6',license='CC0',file_bytes=f.stat().st_size,source_md5=md5,source_sha256=sha,rows=8819,stance_phase_samples=101,dataset_subject_keys=len(keys),unique_people_not_asserted=True,aggregation='normalize each stance trial to its mean then average equally per dataset/subject key; no person-level data exported',train_keys=int((~test).sum()),holdout_keys=int(test.sum()),phase_percent=list(range(101)),fit_mean_unit_stance_load=sav(fit),all_mean=sav(allmean),holdout_mean=sav(held.mean(0)),holdout_p10=sav(np.percentile(held,10,axis=0)),holdout_p90=sav(np.percentile(held,90,axis=0)),fit_vs_holdout_mean_rmse=float(np.sqrt(np.mean((fit-held.mean(0))**2))),constant_vs_holdout_mean_rmse=float(np.sqrt(np.mean((1-held.mean(0))**2))))
Path('Gutenberg-Vertical-Stance-Aggregate.json').write_text(json.dumps(out,indent=2)+'\n');print({k:v for k,v in out.items()if not isinstance(v,list)});print('phase shape', [(i,round(fit[i],3)) for i in range(0,101,10)])
