from pathlib import Path
import subprocess,csv,numpy as np,json
D=Path('.');source=(D/'gait-smoothing-baseline.hpp').read_text();checks=[]
for duration,lead,lead_coeff in [(.46,.30,.70),(.46,.32,.73),(.44,.28,.68),(.44,.31,.70),(.43,.30,.70),(.44,.33,.75)]:
 s=source.replace('duration=.46-.085','duration='+str(duration)+'-.085').replace('std::min(.60,.27+speed*duration*.64)','std::min(.66,'+str(lead)+'+speed*duration*'+str(lead_coeff)+')');(D/'gait.hpp').write_text(s)
 try:
  subprocess.run(['g++','-std=c++17','-O2','-pthread','probe.cpp','-o','probe-tune'],check=True,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
  ret=subprocess.run(['./probe-tune','tune.csv'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
  if ret.returncode:print('reject',duration,lead,lead_coeff,flush=True);continue
  from collections import defaultdict
  a=defaultdict(list)
  for r in csv.DictReader(open(D/'tune.csv')):
   if r['fixture']=='0':a[int(r['actor'])].append(float(r['root_z']))
  mins=[];sd=[];maxa=[];mean=[]
  for z in a.values():
   v=np.diff(z)*60;sr=v[120:440];mins.append(np.min(sr));sd.append(sr.std());mean.append(sr.mean());maxa.append(float(np.max(abs(np.diff(v)*60))))
  item=dict(duration=duration,lead=lead,lead_coeff=lead_coeff,min_speed=float(min(mins)),max_sd=float(max(sd)),mean_speed=float(np.mean(mean)),max_accel=float(max(maxa)));checks.append(item);print(item,flush=True)
 except Exception as e:print('reject',duration,lead,lead_coeff,str(e),flush=True)
(D/'gait.hpp').write_text(source);(D/'tuning-receipt.json').write_text(json.dumps(checks,indent=2))
