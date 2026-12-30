"""Canonical ordinary rotation serialization; not an inferred anatomical frame."""
from pathlib import Path
import json,math
from joint_gate import validate_pose
D=json.loads(Path(__file__).with_name('joint-orientation.json').read_text())
def dot(a,b):return sum(x*y for x,y in zip(a,b))
def norm(a):return math.sqrt(dot(a,a))
def scale(a,k):return tuple(x*k for x in a)
def add(a,b):return tuple(x+y for x,y in zip(a,b))
def conj(q):return (q[0],-q[1],-q[2],-q[3])
def mul(p,q):
 a,b,c,d=p;e,f,g,h=q
 return (a*e-b*f-c*g-d*h,a*f+b*e+c*h-d*g,a*g-b*h+c*e+d*f,a*h+b*g-c*f+d*e)
def normq(q):
 if len(q)!=4 or not all(type(t) in (int,float) and abs(t)<1e6 and math.isfinite(t) for t in q):raise ValueError('invalid quaternion')
 n=norm(q)
 if abs(n-1)>1e-8:raise ValueError('quaternion is not unit length')
 r=scale(q,1/n)
 return scale(r,-1) if r[0]<0 else r
def exp(v):
 a=norm(v)
 if a<1e-16:return (1.,0.,0.,0.)
 return (math.cos(a/2),*scale(v,math.sin(a/2)/a))
def log(q):
 q=normq(q);v=q[1:];s=norm(v)
 if s<1e-16:return (0.,0.,0.)
 a=2*math.atan2(s,q[0])
 if a>=math.pi-1e-10:raise ValueError('principal rotation branch singular')
 return scale(v,a/s)
def lookup(k):
 r=D['joint_records'].get(k)
 if not r or r['mode']!='rotation':raise ValueError('no independent rotation for '+str(k))
 return r
def compose(k,axes):
 r=lookup(k);p=validate_pose({k:axes})[k]
 swing=(0.,0.,0.);tw=(1.,0.,0.,0.)
 for n,v in p.items():
  vec=scale(r['basis'][n],v)
  if n==r['twist_axis']:tw=exp(vec)
  else:swing=add(swing,vec)
 return normq(mul(exp(swing),tw))
def decompose(k,q):
 r=lookup(k);q=normq(q);axis=r['twist_axis'];out={}
 if axis:
  u=r['basis'][axis];t=dot(q[1:],u);n=math.hypot(q[0],t)
  if n<1e-10:raise ValueError('indeterminate swing-twist split')
  tw=(q[0]/n,*scale(u,t/n))
  out[axis]=dot(log(tw),u)
  swing=mul(q,conj(tw))
 else:swing=q
 v=log(swing);project=(0.,0.,0.)
 for key,u in r['basis'].items():
  if key!=axis:out[key]=dot(v,u);project=add(project,scale(u,out[key]))
 if norm(add(v,scale(project,-1)))>1e-8:raise ValueError('unsupported off-axis rotation')
 out=validate_pose({k:out})[k]
 q2=compose(k,out)
 # q and -q same orientation, but quaternion representation alone cannot encode extra turns.
 if 1-abs(dot(q2,q))>1e-10:raise ValueError('orientation reconstruction residual')
 return out
def gate(legacy,angles=None,enabled=False):
 """Enabling stages (never mutates) a separate orientation result; disabled returns unmodified legacy payload exactly."""
 if not enabled:return legacy
 if not isinstance(angles,dict):raise ValueError('angles must be a dict')
 out={}
 for k,a in angles.items():out[k]=compose(k,a)
 return out
def heading_check(old_heading,requested_heading,planted,old_anchor,new_anchor):
 """Policy-only guard. The terrain/locomotor planner owns heading; this does not move or steer a body."""
 vals=[old_heading,requested_heading,*old_anchor,*new_anchor]
 if len(old_anchor)!=3 or len(new_anchor)!=3 or not all(type(t) in (int,float) and abs(t)<1e10 and math.isfinite(t) for t in vals):raise ValueError('invalid heading or anchor state')
 delta=math.remainder(requested_heading-old_heading,math.tau)
 # While planted, preserve the exact original heading and position representation.
 if planted and (abs(delta)>1e-12 or norm(add(new_anchor,scale(old_anchor,-1)))>1e-10):raise ValueError('contact-bound heading or anchor cannot teleport')
 return (old_heading,tuple(old_anchor)) if planted else (old_heading+delta,tuple(new_anchor))
