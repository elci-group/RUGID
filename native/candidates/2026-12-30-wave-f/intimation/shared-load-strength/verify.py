import csv, math, json, pathlib
P=pathlib.Path(__file__).parent
summary={};dt=1/60;M=24.;C=340.;K=40.;g=.12
for i in range(5):
 d=P/f'q{i}';r=list(csv.DictReader(open(d/'trace.csv')))
 last=None;maxF=0;maxM=0;maxE=0;maxgap=0;simul=0;w=[0.,0.,0.]
 for j,x in enumerate(r):
  v={k:float(a) for k,a in x.items()}
  assert int(v['tick'])==j
  q,vel=v['q'],v['v']; F=[v['FA'],v['FB'],v['FC']]; assert F[0]<=0 and F[1]>=0 and F[2]>=0
  for n,k in enumerate('ABC'):
   actual=abs(F[n]);assert actual<=v['cap'+k]*(1-v['fat'+k])+1e-9
   assert actual<=v['capFrict'+k]+1e-9 and actual<=v['moment'+k]+1e-9
   assert abs(v['load'+k+'0']+v['load'+k+'1']-v['normal'+k])<1e-6
   if actual>0:
    assert v['grip'+k]==1 and v[k.lower()+'gap0']<.014 and v[k.lower()+'gap1']<.014
    maxgap=max(maxgap,v[k.lower()+'gap0'],v[k.lower()+'gap1'])
    assert abs(v['momResidual'+k])<=.06
    maxM=max(maxM,abs(v['momResidual'+k]))
  net=sum(F)-C*vel-K*q;assert abs(net-v['net'])<1e-9
  acc=net/M;assert abs(acc-v['accel'])<1e-10
  nq=q+vel*dt+0.5*acc*dt*dt;nv=vel+acc*dt
  if last:assert abs(q-last[0])<1e-11 and abs(vel-last[1])<1e-11
  last=(nq,nv);assert abs(M*(nv-vel)/dt-net)<1e-9
  E=.5*M*(nv*nv-vel*vel)+.5*K*(nq*nq-q*q);dx=nq-q;err=E-(sum(F)*dx-C*vel*dx)
  assert abs(err-v['energyResidual'])<1e-9
  maxF=max(maxF,abs(v['forceResidual']));maxE=max(maxE,abs(err))
  simul+=all(abs(x)>1 for x in F)
  for n in range(3):w[n]+=F[n]*dx
  if j<len(r)-1:assert abs(nq)<g
 assert abs(last[0])>=g
 outcome='main' if last[0]<0 else 'opponents'
 expected=['main','opponents','main','opponents','opponents'][i];assert outcome==expected
 peak=max(range(len(r)),key=lambda j:-float(r[j]['FA']));pk=r[peak]
 summary[i]={'winner':outcome,'ticks':len(r),'seconds':len(r)*dt,'final_position_m':last[0],'simultaneous_three_force_ticks':simul,'peak_main_force_N':-float(pk['FA']),'concurrent_opponent_force_N':float(pk['FB'])+float(pk['FC']),'peak_main_tick':peak,'max_force_residual_N':maxF,'max_body_moment_residual_Nm':maxM,'max_integration_energy_residual_J':maxE,'max_grip_surface_gap_m':maxgap,'work_J':w}
assert (P/'q0/trace.csv').read_bytes()==(P/'repeat/trace.csv').read_bytes()==(P/'media0/trace.csv').read_bytes()
assert summary[0]['simultaneous_three_force_ticks']==summary[0]['ticks'] and summary[2]['ticks']<summary[0]['ticks']
assert summary[3]['peak_main_force_N']==0
assert summary[4]['peak_main_force_N']<=36.4+1e-8
(P/'qualification.json').write_text(json.dumps(summary,indent=2)+'\n')
print(json.dumps(summary,indent=2))
