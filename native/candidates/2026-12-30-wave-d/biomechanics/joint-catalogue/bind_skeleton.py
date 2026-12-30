"""Read-only semantic bone-ID crosswalk. An association is NOT a solved pivot, axis or skin weight."""
import csv, io, json, sys, hashlib, zipfile, re, struct, pathlib, collections, math
from catalogue import joints
P=pathlib.Path
base=P(__file__).resolve().parent
def sha(b):return hashlib.sha256(b).hexdigest()
registry,actors,output=P(sys.argv[1]),P(sys.argv[2]),P(sys.argv[3])
src=zipfile.ZipFile(registry).read('registry-206-complete-shapes.csv')
rows=list(csv.DictReader(io.StringIO(src.decode())))
lookup={r['name'].lower():r for r in rows}
assert len(lookup)==206==len(set(x['id'] for x in rows))
def vertebra(n):
 if n=='S1':return 'sacrum'
 return next(i for i in lookup if i.endswith('('+n.lower()+')'))
out={}
def record(k,side,bones):
 assert k in joints,k
 desc=[name if not name.startswith('$') else side+' '+name[1:] for name in bones]
 assert len(desc)==len(set(desc))
 out[k]=[lookup[x]['id'] for x in desc]
num='first second third fourth fifth sixth seventh eighth ninth tenth eleventh twelfth'.split()
record('jaw','',['mandible','left temporal bone','right temporal bone'])
record('neck','',['occipital bone']+[vertebra('C'+str(i)) for i in range(1,8)])
record('trunk','',[vertebra('T'+str(i)) for i in range(1,13)]+[vertebra('L'+str(i)) for i in range(1,6)]+['sacrum'])
record('atlas_axis_median','',[vertebra('C1'),vertebra('C2')])
record('sacrococcygeal','',['sacrum','coccyx'])
record('pubic_symphysis','',['left hip bone','right hip bone'])
record('suture.sagittal','',['left parietal bone','right parietal bone'])
record('suture.internasal','',['left nasal bone','right nasal bone'])
record('suture.intermaxillary','',['left maxilla','right maxilla'])
record('suture.median_palatal','',['left palatine bone','right palatine bone','left maxilla','right maxilla'])
for key in joints:
 if key.startswith(('disc.','facet.')):
  a,b=key.split('.')[1].split('_');record(key,'',[vertebra(a),vertebra(b)])
for st,side in [('L','left'),('R','right')]:
 def R(key,*bones):record(key+'.'+st,side,bones)
 R('tmj','$temporal bone','mandible');R('occiput_atlas','occipital bone',vertebra('C1'))
 R('atlas_axis_lateral',vertebra('C1'),vertebra('C2'))
 R('incudomallear','$malleus','$incus');R('incudostapedial','$incus','$stapes');R('stapes_oval_window','$stapes','$temporal bone')
 for x,b1,b2 in [('coronal','frontal bone','$parietal bone'),('lambdoid','occipital bone','$parietal bone'),('squamous','$temporal bone','$parietal bone'),('sphenofrontal','sphenoid bone','frontal bone'),('sphenoparietal','sphenoid bone','$parietal bone'),('sphenosquamous','sphenoid bone','$temporal bone'),('sphenozygomatic','sphenoid bone','$zygomatic bone'),('zygomaticomaxillary','$zygomatic bone','$maxilla'),('frontozygomatic','frontal bone','$zygomatic bone'),('nasomaxillary','$nasal bone','$maxilla'),('frontomaxillary','frontal bone','$maxilla'),('palatomaxillary','$palatine bone','$maxilla'),('lacrimomaxillary','$lacrimal bone','$maxilla')]:R('suture.'+x,b1,b2)
 R('suture.conchomaxillary','$inferior nasal concha','$maxilla');R('suture.ethmoidomaxillary','ethmoid bone','$maxilla');R('suture.vomeromaxillary','vomer','$maxilla')
 R('sacroiliac','sacrum','$hip bone')
 for i in range(1,13):
  rib='$'+num[i-1]+' rib'
  # Canonical two-body head joints except common single-body ribs; rib 10 varies.
  ribs=[rib,vertebra('T'+str(i))]+([vertebra('T'+str(i-1))] if 2<=i<=9 else [])
  R('costovertebral.'+str(i),*ribs)
  if i<=10:R('costotransverse.'+str(i),rib,vertebra('T'+str(i)))
 R('shoulder','$humerus','$scapula','$clavicle','sternum');R('sc','sternum','$clavicle');R('ac','$clavicle','$scapula')
 R('glenohumeral','$scapula','$humerus')
 R('elbow','$humerus','$ulna','$radius');R('humeroulnar','$humerus','$ulna');R('humeroradial','$humerus','$radius')
 for k in ['forearm','proximal_radioulnar','distal_radioulnar','interosseous.forearm']:R(k,'$radius','$ulna')
 carpal=['$'+k for k in ['scaphoid','lunate','triquetral','pisiform','trapezium','trapezoid','capitate','hamate']]
 R('wrist','$radius',*carpal);R('radiocarpal','$radius',*carpal[:3]);R('midcarpal',*carpal[:3],*carpal[4:]);R('intercarpal',*carpal);R('pisotriquetral','$pisiform','$triquetral')
 for i,n in enumerate(['thumb','index','middle','ring','little']):
  m='$'+num[i]+' metacarpal bone';stem='$'+n+('' if i==0 else ' finger')+', '
  R(n+'.cmc',*([['$trapezium'],['$trapezium','$trapezoid','$capitate'],['$capitate'],['$capitate','$hamate'],['$hamate']][i]),m)
  R(n+'.mcp',m,stem+'proximal phalanx')
  if not i:R(n+'.ip',stem+'proximal phalanx',stem+'distal phalanx')
  else:
   R(n+'.pip',stem+'proximal phalanx',stem+'middle phalanx');R(n+'.dip',stem+'middle phalanx',stem+'distal phalanx')
 for i in range(2,5):R('intermetacarpal.'+str(i)+'_'+str(i+1),'$'+num[i-1]+' metacarpal bone','$'+num[i]+' metacarpal bone')
 R('hip','$hip bone','$femur');R('knee','$femur','$tibia','$patella');R('tibiofemoral','$femur','$tibia');R('patellofemoral','$patella','$femur')
 for k in ['tibiofibular_proximal','tibiofibular_distal','interosseous.leg']:R(k,'$tibia','$fibula')
 R('ankle','$tibia','$fibula','$talus');R('talocrural','$tibia','$fibula','$talus');R('subtalar','$calcaneus','$talus');R('talonavicular','$talus','$navicular');R('calcaneocuboid','$calcaneus','$cuboid')
 c=['$medial cuneiform','$intermediate cuneiform','$lateral cuneiform']
 R('cuneonavicular','$navicular',*c);R('intercuneiform',*c);R('cuneocuboid',c[-1],'$cuboid');R('cuboideonavicular_variable','$cuboid','$navicular')
 for i,n in enumerate(['big toe','second toe','third toe','fourth toe','little toe']):
  m='$'+num[i]+' metatarsal bone';stem='$'+n+', '; k='toe'+str(i+1)
  R('tarsometatarsal.'+str(i+1),m,([*c,'$cuboid','$cuboid'])[i])
  if i:R('intermetatarsal.'+str(i)+'_'+str(i+1),m,'$'+num[i-1]+' metatarsal bone')
  R(k+'.mtp',m,stem+'proximal phalanx')
  if not i:R(k+'.ip',stem+'proximal phalanx',stem+'distal phalanx')
  else:R(k+'.pip',stem+'proximal phalanx',stem+'middle phalanx');R(k+'.dip',stem+'middle phalanx',stem+'distal phalanx')
# Verify actual neutral actor segment headers, mirror pairs and unique slot identities.
rig={}
for p in sorted(actors.glob('*.thm')):
 with open(p,'rb') as fp:h=fp.read(20+43*24)
 assert h[:8]==b'THUMV003' and struct.unpack_from('<III',h,8)[::2]==(43,3)
 q=list(struct.iter_unpack('<6f',h[20:]))
 for i,seg in enumerate(q):
  assert all(map(math.isfinite,seg)) and math.dist(seg[:3],seg[3:])>1e-6
 assert q[1][0]<0<q[22][0]
 rig[p.name]={'header_sha256':sha(h),'negative_x_shoulder_m':q[1][0],'positive_x_shoulder_m':q[22][0]}
assert len(rig)==10
bound={k:v['native_slot'] for k,v in joints.items() if v['native_slot'] is not None}
assert sorted(bound.values())==list(range(1,43))
ids=set(sum(out.values(),[]));all_ids={x['id']:x['name'] for x in rows}
result=dict(schema='rugid.joint-semantic-binding/0.1',registry_csv_sha256=sha(src),source_zip_sha256=sha(registry.read_bytes()),source_note='BodyParts3D/DBCLS original (CC BY-SA 2.1 Japan), Z-Anatomy/BodyParts3D supplement (CC BY-SA 4.0), see original separately licensed packages. Identity only, NO mesh redistribution; zero subject-specific calibrated pivots/axes and zero anatomical joint contact calibrations.',registry_identity_count=len(rows),asset_semantics='Source atlas identity membership; family aggregates list bones involved, not pairwise contact surfaces. Typical variants, especially rib 10 and midfoot, require per donor review. Missing teeth/cartilages etc are not faked. Hyoid is deliberately not attached by fictitious joint.',unreferenced_atlas_names=[v for k,v in all_ids.items() if k not in ids],atlas_name_by_id=all_ids,atlas_members=out,native_slot_by_joint=bound,native_actors=rig,rig_note='Actor 43 slots (0 shared body and 21 per side). Mapping names a compatible local link, NOT a demonstrated per-DOF controller or anatomical attachment. Thumb three authoring channels are proxies. Actor positive X performer-left, negative X performer-right in checked CMU gait files, not anatomical labels embedded in THUMV003.',atlas_unmapped_records=sorted(set(joints)-set(out)))
output.write_text(json.dumps(result,indent=1,sort_keys=True)+'\n')
print('registry IDs',len(rows),'used',len(ids),'records associated',len(out),'unbound registry names',result['unreferenced_atlas_names'],'slots',len(bound),'actors',len(rig))
