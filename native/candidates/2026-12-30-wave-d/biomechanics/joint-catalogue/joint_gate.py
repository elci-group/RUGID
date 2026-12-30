"""Opt-in, atomic, signed physiological pose validation for animation commands.
Missing coordinates default to neutral (this is a complete sparse pose, NOT a delta).
Joint axes are authoring coordinates, not world Euler orientation or a tissue model.
"""
from math import radians, degrees, remainder, tau, isfinite, pi
from pathlib import Path
import json
DB=json.loads(Path(__file__).with_name('joint-catalogue.json').read_text())
def lookup(joint):
    if joint not in DB['joints']:raise ValueError('unknown joint: '+str(joint))
    return DB['joints'][joint]
def validate_pose(pose,enabled=True,encoding='signed'):
    if not enabled:return pose
    if type(pose)!=dict or encoding not in ('signed','wrapped'):raise ValueError('invalid pose or encoding')
    result={}
    for j,axes in pose.items():
        row=lookup(j)
        if type(axes)!=dict:raise ValueError('axis mapping required')
        if row['control'] not in ('aggregate','authored'):raise ValueError('cannot command '+j+': '+row['control'])
        accepted={}
        for name,v in axes.items():
            if name not in row['axes']:raise ValueError('unsupported axis: '+str(name))
            x=row['axes'][name];lo,hi=x['visual_envelope']
            if type(v) not in (int,float) or (type(v)==int and abs(v)>10**306) or not isfinite(v):raise ValueError('nonfinite/invalid value')
            if x['unit']=='deg':
                if encoding=='wrapped':
                    if not(0<=v<tau):raise ValueError('wrapped representation requires [0,2pi)')
                    v=remainder(v,tau) # choose unique signed branch around neutral
                lo,hi=radians(lo),radians(hi)
            else:lo,hi=lo/1000,hi/1000
            if v<lo-1e-12 or v>hi+1e-12:raise ValueError('outside visual profile: '+j+'.'+name)
            accepted[name]=max(lo,min(hi,v))
        if row['family']=='shoulder_complex':
            f,a=degrees(accepted.get('flexion',0)),degrees(accepted.get('abduction',0))
            if (f/(165 if f>=0 else 35))**2+(a/(165 if a>=0 else 10))**2>1+1e-12:
                raise ValueError('combined shoulder swing beyond authored cone')
        result[j]=accepted
    return result
if __name__=='__main__':
 import argparse,sys
 p=argparse.ArgumentParser(description=__doc__);g=p.add_mutually_exclusive_group(required=True)
 g.add_argument('--joint');g.add_argument('--validate',help='nested pose JSON; SI radians/metres')
 p.add_argument('--encoding',choices=['signed','wrapped'],default='signed');p.add_argument('--off',action='store_true')
 a=p.parse_args()
 try:print(json.dumps(lookup(a.joint) if a.joint else validate_pose(json.loads(a.validate),not a.off,a.encoding),sort_keys=True,allow_nan=False))
 except (ValueError,TypeError) as e:print(str(e),file=sys.stderr);sys.exit(2)
