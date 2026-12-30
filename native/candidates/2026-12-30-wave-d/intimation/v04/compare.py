from fit import *
import struct
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
ROOT=Path('/tmp/sol-merge-1515/source-assets/humans')
length=[]
for f in sorted(ROOT.glob('*.thm')):
 a=np.frombuffer(f.read_bytes()[20:20+43*24],'<f4').reshape(43,2,3)
 arms=[]
 for j in (1,22):
  arms.append((int(a[j,0,0]>0),np.linalg.norm(a[j+1,0]-a[j,0]),np.linalg.norm(a[j+2,0]-a[j+1,0])))
 length.append(sorted(arms))
assert len(length)==10
res={}
plot={}
for d in ['normal','slow']:
 fit=truth[d];coef=np.array(fit['coefficients']);hold,n=cycles(Path(fit['test_trial']))
 olderr=[];newerr=[];shouldererr=[];headerr=[];headstatic=[]
 for ph,t,sec in hold:
  q=X(ph)@coef.T
  for si in range(2):
   sgn=-1 if si==0 else 1
   swing=np.where(ph<.012,-1,np.where(ph<.5,1,np.where(ph<.512,-1,0)))
   step=np.where(swing==1,(ph-.012)/.488,np.where(swing==0,(ph-.512)/.488,0.))
   cyc=np.where(swing<0,0,np.sin(2*np.pi*step)*np.where(swing==si,-1,1))
   amp=1 if d=='normal' else .75
   oldU=unit(np.stack([np.full_like(ph,sgn*.12),np.full_like(ph,-.97),.09+.22*cyc*amp],axis=1))
   oldL=unit(np.stack([np.full_like(ph,sgn*.05),np.full_like(ph,-.95),.30+.26*cyc*amp],axis=1))
   i=si*15
   targetU=unit(t[:,i:i+3]);targetL=unit(t[:,i+3:i+6]);newU=unit(q[:,i:i+3]);newL=unit(q[:,i+3:i+6])
   for actor in length:
    _,u,l=actor[si];target=targetU*u+targetL*l;old=oldU*u+oldL*l;new=newU*u+newL*l
    olderr.extend(np.linalg.norm(old-target,axis=1));newerr.extend(np.linalg.norm(new-target,axis=1))
    if actor==length[8] and si==0 and d=='normal':plot={'phase':ph,'target':target,'baseline':old,'refined':new}
  # Absolute gaze is not cloned; compare phase-varying local direction only.
  for i in (39,42):
   h=unit(t[:,i:i+3]);pred=unit(q[:,i:i+3]);hm=h-h.mean(0);pm=pred-pred.mean(0)
   headerr.extend(np.linalg.norm(hm-pm,axis=1));headstatic.extend(np.linalg.norm(hm,axis=1))
  shouldererr.extend(np.linalg.norm(unit(t[:,33:36])-unit(q[:,33:36]),axis=1))
 res[d]={'wrist_samples':len(newerr),'old_wrist_rmse_m':float(np.sqrt(np.mean(np.square(olderr)))),'point_fit_wrist_rmse_m':float(np.sqrt(np.mean(np.square(newerr)))),'head_phase_direction_rmse':float(np.sqrt(np.mean(np.square(headerr)))),'head_fixed_direction_rmse':float(np.sqrt(np.mean(np.square(headstatic))))}
# Compare source retargeting target fit (no claim these are full runtime baseline world positions)
def metrics(path):
 a=np.genfromtxt(path,delimiter=',',names=True);a=a.reshape(40,600);s=a[:,100:450];r=np.stack([a['root_x'],a['root_z']],axis=-1);v=np.diff(r,axis=1)*60
 footL=s['left_planted']>0;footR=s['right_planted']>0
 return {'flat_mean_mps':float(np.linalg.norm(v[::4,100:449],axis=-1).mean()),'flat_stance_fraction':float((footL[::4].mean()+footR[::4].mean())/2),'flat_double_support_fraction':float((footL[::4]&footR[::4]).mean()),'flat_step_rate_hz':float(((s['steps'][::4,-1]-s['steps'][::4,0])*60/349).mean()),'max_planar_accel':float(np.max(np.linalg.norm(np.diff(v,axis=1)*60,axis=-1))),'end_speed':float(np.max(np.linalg.norm(v[:,-1],axis=-1)))}
res['prior_runtime']=metrics('/tmp/rugid-movement-intimation-v03/trace.csv');res['refined_runtime']=metrics('trace.csv')
res['refined_runtime']['stance_checks']=sum(int(x.split('stanceChecks ')[1]) for x in Path('checks.log').read_text().splitlines())
Path('comparison.json').write_text(json.dumps(res,indent=2)+'\n');print(json.dumps(res,indent=2))
plt.style.use('dark_background');fig,ax=plt.subplots(1,2,figsize=(12,4.8),facecolor='#14232b')
for axis in ax:axis.set_facecolor('#182a34');axis.grid(alpha=.15);axis.spines[['top','right']].set_visible(False)
for name,c in [('target','#f5de9a'),('baseline','#f08d83'),('refined','#71dacc')]:
 q=plot[name];ax[0].plot(plot['phase']*100,q[:,2]*100,label=name,linewidth=2,color=c)
ax[0].set(title='Right wrist: forward/back relative to shoulder',xlabel='Held-out normal stride phase (%)',ylabel='Displacement (cm)');ax[0].legend()
x=np.arange(2);old=[res[d]['old_wrist_rmse_m']*100 for d in ('normal','slow')];new=[res[d]['point_fit_wrist_rmse_m']*100 for d in ('normal','slow')];ax[1].bar(x-.18,old,.36,color='#f08d83',label='0.3 arm formula');ax[1].bar(x+.18,new,.36,color='#71dacc',label='0.4 measured point fit')
ax[1].set_xticks(x,['Normal','Slow']);ax[1].set(title='Held-out retargeted wrist error across all rigs',ylabel='RMSE (cm)');ax[1].legend()
for i,(a,b) in enumerate(zip(old,new)):ax[1].text(i-.18,a+.15,f'{a:.1f}',ha='center');ax[1].text(i+.18,b+.15,f'{b:.1f}',ha='center')
fig.suptitle('RUGID movement intimation • phase-matched point equivalence',x=.5,fontsize=17,fontweight='bold');fig.text(.5,.025,'Separate CMU walking trials, two speed regimes, source arm lengths. Target-fit comparison; not a full-game tracking error.',ha='center',color='#b5c4cb',fontsize=9);fig.tight_layout(rect=(0,.06,1,.91));fig.savefig('RUGID-Point-Equivalence-Review.png',dpi=145,facecolor=fig.get_facecolor())
