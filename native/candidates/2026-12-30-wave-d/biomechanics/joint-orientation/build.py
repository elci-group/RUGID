from pathlib import Path
import hashlib,json,math,struct,sys
P=Path
D=json.loads(P('joint-catalogue.json').read_text())
src={
'isb1':{'url':'https://pubmed.ncbi.nlm.nih.gov/11934426/','subject':'Ankle, hip and spine reporting frames; anatomical joint axes should be defined locally.'},
'isb2':{'url':'https://pubmed.ncbi.nlm.nih.gov/15844264/','subject':'Separate segment-local coordinate systems in shoulder, elbow, wrist and hand reporting.'},
'turn':{'url':'https://pubmed.ncbi.nlm.nih.gov/10368408/','subject':'Step-turn and spin-turn strategies differ; supporting and swinging legs contribute differently to ordinary direction changes.'},
'circle':{'url':'https://pubmed.ncbi.nlm.nih.gov/16311202/','subject':'Single-radius curved walking showed condition-dependent inside and outside limb kinematics; not a universal prescription.'},
'gaze':{'url':'https://pubmed.ncbi.nlm.nih.gov/11710455/','subject':'Head orientation and gaze lead and coordinate with ordinary direction changes.'},
'arm':{'url':'https://pubmed.ncbi.nlm.nih.gov/19181900/','subject':'Arm movement and torso/pelvis mechanical coordination contribute to normal locomotion.'},
}
def cross(a,b):return [a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]]
def dot(a,b):return sum(x*y for x,y in zip(a,b))
def scale(a,k):return [x*k for x in a]
def sub(a,b):return [x-y for x,y in zip(a,b)]
def unit(a):
 n=math.sqrt(dot(a,a));assert n>1e-7;return scale(a,1/n)
records={};families=set()
for k,a in D['joints'].items():
 side=k[-1] if k.endswith(('.R','.L')) else ''
 sign=-1 if side=='R' else 1;X=[1,0,0];Y=[0,1,0];Z=[0,0,1]
 # These are canonical avatar-local policy axes. No physical nerve or landmark inference.
 table={};mode='held';role='not independently driven';refs=[];twist=None
 if a['control'] in ('aggregate','authored'):
  mode='rotation'
  f=a['family'];families.add(f)
  if k=='jaw':
   mode='scalar';role='Incisal-gap scalar only; rotation/translation decomposition held.';refs=[]
  elif k in ('neck','trunk'):
   table={'flexion':X,'turn_left':Y,'bend_left':scale(Z,-1)};twist='turn_left'
   role='Head/gaze follows local direction or trunk balances turning; axial pose relative to pelvis or torso. Never world yaw.'
   refs=['isb1','gaze']
  elif f=='shoulder_complex':
   table={'flexion':scale(X,-1),'abduction':scale(Z,sign),'internal_rotation':scale(Y,-sign)};twist='internal_rotation'
   role='Coupled shoulder swing and axial twist, relative torso. Arm swing complements changing direction.'
   refs=['isb2','arm']
  elif f=='hip':
   table={'flexion':scale(X,-1),'abduction':scale(Z,sign),'internal_rotation':scale(Y,-sign)};twist='internal_rotation'
   role='Independent local thigh orientation relative pelvis; inside/outside stride may differ. Global progression not absorbed as hip axial angle.'
   refs=['isb1','turn','circle']
  elif f=='knee_complex':
   table={'flexion':X};role='Forward anatomical flexion only; no free local axial turn, no reverse hinge.'
   refs=['turn','circle']
  elif f=='ankle_complex':
   table={'dorsiflexion':scale(X,-1)};role='Local foot pitch relative shank. Foot heading is a stance contact/swing planner property, never an extra ankle-yaw axis. Complex hindfoot articulation held.'
   refs=['isb1','turn','circle']
  elif f=='elbow_flexion':
   table={'flexion':scale(X,-1)};role='Ordinary arm flexion; no shoulder or forearm axial duplicate.'
   refs=['isb2','arm']
  elif f=='forearm_rotation':
   table={'pronation':scale(Y,-sign)};role='One axial coordinate shared by both radioulnar joints; independent radius/ulna weighting not established.'
   refs=['isb2']
  elif f=='wrist_complex':
   table={'flexion':scale(X,-1),'radial_deviation':scale(Z,sign)};role='Canonical hand bending/spread frame. No forearm rotation owned by wrist.'
   refs=['isb2']
  elif f=='hallux_mtp':
   table={'dorsiflexion':scale(X,-1)};role='Local toe pitch; no link in present actor rig.'
   refs=['isb1']
  else:
   table={'flexion':scale(X,-1)}
   for name in ('spread','palmar_abduction'):
    if name in a['axes']:table[name]=scale(Z,sign)
   role='Local authored canonical digit direction; source actor frame only a proxy. Thumb opposition not represented as a true anatomical saddle axis.'
   refs=['isb2']
 if mode=='rotation':assert set(table)==set(a['axes']),(k,table,a)
 records[k]={'mode':mode,'basis':table,'twist_axis':twist,'turn_role':role,'references':refs,'native_slot':a['native_slot'],'owner':a['ownership'] or None,'calibration':'game_local_policy' if mode=='rotation' else ('scalar_only' if mode=='scalar' else 'held_no_independent_rotation')}
frames={}
for fn in sorted(P(sys.argv[1]).glob('*.thm')):
 h=fn.open('rb').read(20+43*24)
 assert h[:8]==b'THUMV003' and struct.unpack_from('<III',h,8)[::2]==(43,3)
 segs=list(struct.iter_unpack('<6f',h[20:]));rows={}
 for k,r in records.items():
  ix=r['native_slot']
  if ix is None:continue
  p=segs[ix][:3];q=segs[ix][3:];distal=unit(sub(q,p))
  longitudinal='z' if r['mode']=='rotation' and D['joints'][k]['family']=='ankle_complex' else 'y'
  if longitudinal=='z':
   z=distal;y=unit(sub([0,1,0],scale(z,dot(z,[0,1,0]))));x=unit(cross(y,z))
  else:
   y=scale(distal,-1);z0=[0,0,1]
   if abs(dot(y,z0))>.98:z0=[0,1,0] if abs(dot(y,[0,1,0]))<.98 else [1,0,0]
   z=unit(sub(z0,scale(y,dot(z0,y))));x=unit(cross(y,z))
   z=unit(cross(x,y))
  rows[k]={'slot':ix,'source_start_m':list(p),'source_end_m':list(q),'frame_xyz':[x,y,z],'status':'segment_endpoint_frame_proxy_not_anatomical_pivot'}
 frames[fn.name]={'header_sha256':hashlib.sha256(h).hexdigest(),'frames':rows}
assert len(frames)==10
res={'schema':'rugid.joint-orientation/0.2','catalogue_sha256':hashlib.sha256(P('joint-catalogue.json').read_bytes()).hexdigest(),'coordinate_system':'Canonical local avatar +X left, +Y up, +Z forward; all frames right handed. Basis vectors encode axial signed rotations in canonical frame. Distal limb long axis is -Y, foot long axis +Z, head/trunk axis +Y. These are authoring coordinates, not ISB-certified anatomical landmarks. Quaternion order [w,x,y,z]. Angles SI.','composition':'q = exp(swing_vector) * twist, swing is vector sum of non-twist signed policy coordinates. Inverse uses quaternion twist projection, then swing logarithm. Principal branch only; singular 180 degree rotations rejected. Held/fixed and scalar-only excluded.','turn_contract':'World heading/advance assigned to contact-aware root and swing-foot planner. Stance heading and anchor held while committed; ordinary ankle owns pitch only. Ground normal and toe/sole roll belong to contact solver; no unsupported yaw transferred into ankle. Inside/outside hip angles based on caller local motion; no standing hinge reversal.','references':src,'joint_records':records,'actor_frames':frames}
P('joint-orientation.json').write_text(json.dumps(res,indent=1,sort_keys=True)+'\n')
