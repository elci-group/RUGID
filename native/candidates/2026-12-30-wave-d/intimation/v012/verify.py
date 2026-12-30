#!/usr/bin/env python3
import pathlib, sys, json, re
D=pathlib.Path(sys.argv[1]) if len(sys.argv)>1 else pathlib.Path('.')
def measures(file):
 data=(D/file).read_text();m={k:{'min':float(lo),'max':float(hi),'witness':[int(x) for x in (a,l,mir,s,t)]} for k,lo,hi,a,l,mir,s,t in re.findall(r'^(\w+) min ([-.\d]+) max ([-.\d]+) actor (\d+) lod (\d+) mirror (\d+) side (\d+) tick (\d+)$',data,re.M)}
 assert len(m)==13 and 'arm_poses 57600' in data
 return m
b,n=measures('angles011-all.log'),measures('angles-final.log')
for key,threshold in [('elbow_plane_flip_step_deg',3),('wrist_fore_to_hand_deg',47),('elbow_hinge_axis_drift_deg',.001),('wrist_local_speed_deg_s',100),('peak_wrist_local_twist_deg',.001)]:assert n[key]['max']<threshold and b[key]['max']>threshold
tot=points=soles=anchors=touch=bb=nn=0
for l in range(3):
 d=(D/f'qa-{l}.log').read_text()
 def get(k):return float(re.search(r'\b'+k+r' ([-.e+\d]+)',d).group(1))
 tot+=int(get('poses'));points+=int(get('all mesh vertices'));soles+=int(get('shoePointsBitwise'));anchors+=int(get('lowerEndpointsBitwise'));touch+=int(get('contactSamples'))
 assert get('armLengthError')<.000001 and get('maxAbsContactGap')<.000010 and get('contactSamples')==get('contactWithin4mm')
 for k in ['boxOverlapVerts','tableOverlapVerts','boxN','tableN']:assert get(k)==0
 for a,c,h in re.findall(r'triangle SAT .*? total (\d+) narrow (\d+) interiorHit (\d+)',d):bb+=int(a);nn+=int(c);assert int(h)==0
assert (tot,points,soles,anchors,touch,bb)==(28800,217042560,14549760,172800,29100,2250924480)
assert (D/'off-011.sha256').read_text()==(D/'off-012.sha256').read_text()
assert '600 geometry and link poses, 40 RGB+depth frames' in (D/'off-012.log').read_text()
a=json.loads((D/'video-info.json').read_text());assert len(a['streams'])==1 and a['streams'][0]['nb_frames']=='384' and a['streams'][0]['width']==1280 and a['streams'][0]['height']==720
rows=json.loads((D/'reference-arm.json').read_text());assert len(rows)==6
print(json.dumps({'scope':'native stationary parcel fixture; candidate, not whole title or console','arms':57600,'poses':tot,'mesh_vertices':points,'contact_samples':touch,'shoe_samples_bitwise':soles,'leg_endpoints_bitwise':anchors,'triangle_box_candidates':bb,'SAT_narrow':nn,'SAT_interior_hits_20um':0,'legacy_digest':(D/'off-012.sha256').read_text().split()[0],'before':b,'after':n},indent=2))
