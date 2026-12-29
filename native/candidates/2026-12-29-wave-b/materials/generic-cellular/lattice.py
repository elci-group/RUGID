"""Generic synthetic cellular engineering coupon. No anatomical geometry or biological calibration."""
import numpy as np, json, hashlib
from collections import Counter
from scipy.linalg import cho_factor,cho_solve
from pathlib import Path
SEED=18014
rng=np.random.default_rng(SEED)
# Real hexagonal face loops, shared vertices/edges, extruded connected layers.
base=[]; index={}; ring=[];edge_count=Counter()
for q in range(4):
 for r in range(3):
  ctr=np.array([1.5*q,np.sqrt(3)*(r+q/2)])
  ids=[]
  for k in range(6):
   p=ctr+np.array([np.cos(k*np.pi/3),np.sin(k*np.pi/3)])
   key=tuple(np.round(p,8))
   if key not in index:index[key]=len(base);base.append(p)
   ids.append(index[key])
  ring.append(ids)
  for a,b in zip(ids,ids[1:]+ids[:1]):edge_count[tuple(sorted((a,b)))]+=1
b=np.array(base); b-=b.mean(axis=0);b/=3
M=len(b);L=5;h=.30
P=[]
for k in range(L):
 for j,(x,z) in enumerate(b):
  shift=rng.uniform(-.045,.045,2) if 0<k<L-1 else np.zeros(2)
  P.append((x+shift[0],h*k,z+shift[1]))
P=np.array(P)
E={}
def add(a,b,kind,k):
 a,b=sorted((a,b));assert a!=b
 E[(a,b)]=(kind,k)
for k in range(L):
 for a,b in sorted(edge_count):
  add(k*M+a,k*M+b,0,1.6 if edge_count[a,b]==1 else 1.)
 # a center-independent diagonal spans the hexagon to prevent in-plane mechanisms
 for ids in ring:
  for i in (1,2,3):add(k*M+ids[0],k*M+ids[i+1],1,.70)
for k in range(L-1):
 for a in range(M):add(k*M+a,(k+1)*M+a,2,1.)
 for a,b in sorted(edge_count):
  add(k*M+a,(k+1)*M+b,3,.75);add(k*M+b,(k+1)*M+a,3,.75)
# Network and positive stiffness checks; all units dimensionless.
K=np.zeros((3*len(P),3*len(P)));edata=[]
for (a,b),(kind,ea) in sorted(E.items()):
 d=P[b]-P[a];length=np.linalg.norm(d);n=d/length;s=ea/length*np.outer(n,n)
 A=slice(a*3,a*3+3);B=slice(b*3,b*3+3)
 K[A,A]+=s;K[B,B]+=s;K[A,B]-=s;K[B,A]-=s
 edata.append((a,b,kind,ea,length,n))
assert np.max(np.abs(K-K.T))<1e-12
free=np.arange(M*3,len(P)*3);fixed=np.arange(M*3)
# A simple elastostatic solver: fixed bottom, smoothly distributed unit loading.
factor=cho_factor(K[np.ix_(free,free)],check_finite=True)
def solve(weights,load=1.):
 f=np.zeros_like(P);f[-M:,1]=-load*weights/weights.sum();F=f.flatten()
 u=np.zeros_like(F);u[free]=cho_solve(factor,F[free]);reaction=K@u-F
 res=np.linalg.norm(reaction[free]);force_sum=(reaction[fixed].reshape(-1,3).sum(0)+f.sum(0))
 energy=.5*u@K@u;work=.5*u@F
 uq=u.reshape(-1,3)
 axial=np.array([ea/l*np.dot(uq[b]-uq[a],n) for a,b,kind,ea,l,n in edata])
 assert res<1e-10 and np.linalg.norm(force_sum)<1e-10 and abs(energy-work)<1e-10 and energy>0
 assert np.all(np.isfinite(axial)) and np.count_nonzero(np.abs(axial)>1e-7)>0
 return dict(u=uq,F=f,reaction=reaction.reshape(-1,3),axial=axial,equilibrium=float(res),force_balance=float(np.linalg.norm(force_sum)),energy=float(energy),work=float(work))
a=solve(np.ones(M));bcase=solve(np.exp(-((P[-M:,0]-.3)**2+P[-M:,2]**2)*3)+.1)
two=solve(np.ones(M),2.);assert np.max(np.abs(two['u']-2*a['u']))<1e-11 and np.max(np.abs(two['axial']-2*a['axial']))<1e-11
again=solve(np.ones(M));assert np.array_equal(again['u'],a['u']) and np.array_equal(again['axial'],a['axial'])
# Verify all lattice levels carry actual internal force across horizontal sections.
def section(case):
 vals=[]
 for k in range(L-1):
  fy=0.
  for ix,(i,j,kind,ea,l,n) in enumerate(edata):
   if i//M<=k<j//M:fy+=case['axial'][ix]*n[1]
  vals.append(float(fy))
 assert np.max(np.abs(np.array(vals)+1))<1e-10
 return vals
def stats(case):
 ax=case['axial'];return {k:case[k] for k in ['equilibrium','force_balance','energy','work']} | {'active_members':int(np.count_nonzero(np.abs(ax)>1e-7)),'section_verticals':section(case)}
audit={'scope':'dimensionless generic engineering coupon; no anatomical or injury calibration','seed':SEED,'hexagonal_cells_per_level':len(ring),'levels':L,'shared_planar_vertices':M,'nodes':len(P),'members':len(E),'uniform':stats(a),'offset_distribution':stats(bcase),'exact_replay':True,'linear_superposition':True}
print(json.dumps(audit,indent=2));Path('audit.json').write_text(json.dumps(audit,indent=2)+'\n')
with open('lattice.txt','w') as f:
 print(len(P),len(E),file=f)
 for p in P:print(*p,file=f)
 for k,(i,j,kind,ea,l,n) in enumerate(edata):print(i,j,kind,a['axial'][k],bcase['axial'][k],file=f)
