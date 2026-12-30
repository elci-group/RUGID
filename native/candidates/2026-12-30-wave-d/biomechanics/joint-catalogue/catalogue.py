"""Versioned native-independent catalogue builder; no medical/person-specific interpretation."""
import json, math, pathlib, sys
ROOT=pathlib.Path(__file__).resolve().parent
refs={
'cdc':{'url':'https://archive.cdc.gov/www_cdc_gov/ncbddd/jointrom/index.html','protocol':'https://stacks.cdc.gov/view/cdc/153157/cdc_153157_DS1.pdf','method':'Examiner passive end range, standard goniometer, degrees. Group means; these are not gait curves, biological limits, or percentile intervals.'},
'hume':{'url':'https://pubmed.ncbi.nlm.nih.gov/2324451/','method':'Electrogoniometry and standard measurements, 11 daily activities. Average functional postures, NOT maximum motion.'},
'ryu':{'url':'https://pubmed.ncbi.nlm.nih.gov/1861019/','method':'Biaxial electrogoniometer, battery of daily tasks; envelope needed for this task set only.'},
'neck':{'url':'https://pubmed.ncbi.nlm.nih.gov/11853078/','method':'Head/cervical active whole-region motion; young adults, three-dimensional measurement. Total sweep, not each direction or each vertebra.'},
'jaw':{'url':'https://pubmed.ncbi.nlm.nih.gov/23997482/','method':'Indian adults 21–70; calibrated ruler interincisal distance during maximum opening. Distance, not condylar angle.'},
'shoulder':{'url':'https://pmc.ncbi.nlm.nih.gov/articles/PMC2841046/','method':'Bone-fixed sensors, unconstrained overhead reaching. Global ratios for raising and lowering are descriptive and differ by phase, not universal per-frame constraints.'},
'hallux':{'url':'https://pubmed.ncbi.nlm.nih.gov/16915976/','method':'Non-weight-bearing passive measurement in matched controls; static results do not predict walking maximum.'},
'spine_std':{'url':'https://www.govinfo.gov/content/pkg/CFR-2025-title38-vol1/pdf/CFR-2025-title38-vol1-part4.pdf','method':'38 CFR 4.71a, spine Note (2). A regional convention, not a population measurement or intervertebral limit.'}}
obs={}
def o(key,source,stat,units,values,conditions):
 obs[key]=dict(source=source,statistic=stat,unit=units,values=values,conditions=conditions)
for nm,pos,v in [
 ('hip.extension','side lying',[18.1,17.4,16.7,13.5]),('hip.flexion','supine',[133.8,130.4,130.8,127.2]),
 ('knee.flexion','supine',[141.9,137.7,137.8,132.9]),('knee.extension','supine; positive here denotes past neutral extension',[1.6,1.0,1.2,.5]),
 ('ankle.dorsiflexion','seated',[13.8,12.7,11.6,11.9]),('ankle.plantarflexion','seated',[62.1,54.6,56.5,49.4]),
 ('shoulder.flexion','supine; shoulder complex, not isolated glenohumeral',[172,168.8,168.1,164]),
 ('elbow.flexion','supine',[150,144.6,148.3,143.5]),('elbow.extension','supine; positive here denotes past neutral extension',[4.7,.8,3.6,-.7]),
 ('forearm.pronation','seated',[82,76.9,80.8,77.7]),('forearm.supination','seated',[90.6,85,87.2,82.4])]:
 o(nm,'cdc','group_mean_passive_endpoint','deg',dict(zip(['women20_44','men20_44','women45_69','men45_69'],v)),pos)
for nm,v in [('finger.mcp',61),('finger.pip',60),('finger.dip',39),('thumb.mcp',21),('thumb.ip',18)]:
 o(nm,'hume','average_functional_flexion','deg',v,'11 daily activities; finger aggregates not per digit or sex')
o('wrist.functional','ryu','task_battery_directional_maxima','deg',dict(flexion=54,extension=60,ulnar_deviation=40,radial_deviation=17),'two-plane wrist electrogoniometry during daily tasks')
o('neck.sagittal','neck','total_sweep','deg',dict(women=136,men=130),'young adults actively flexing and extending; includes both directions')
o('neck.frontal','neck','total_sweep','deg',dict(women=91,men=77),'young adults actively side-bending; includes both directions')
o('neck.standard','spine_std','reference_convention','deg',dict(flexion=45,extension=45,side_bend=45,rotation=80),'whole cervical region relative to torso; not C1-C2 or isolated head')
o('trunk.standard','spine_std','reference_convention','deg',dict(flexion=90,extension=30,side_bend=30,rotation=30),'whole thoracolumbar region relative to pelvis; not individual vertebral discs')
o('jaw.open','jaw','mean_maximum_interincisal_distance','mm',dict(men_mean=51.3,men_sd=8.3),'male subgroup, 21–70 years; no translation to an individual angle')
o('hallux.passive','hallux','mean_passive_dorsiflexion','deg',dict(control_mean=55,control_sd=10.7),'non-weightbearing control group, n=15; not a toe-off target')
o('shoulder.rhythm','shoulder','glenohumeral_elevation_over_scapular_upward_rotation','ratio',dict(raising=2.3,lowering=2.7),'unconstrained overhead reach; depends on task, angle and phase')
joints={}
def add(id,family,kind='hold',axes=None,ref=(),chain='',bind=None,notes=''):
 assert id not in joints
 joints[id]=dict(family=family,control=kind,axes=axes or {},evidence=list(ref),ownership=chain,native_slot=bind,notes=notes)
def d(lo,hi):return {'unit':'deg','visual_envelope':[lo,hi]}
def mm(lo,hi):return {'unit':'mm','visual_envelope':[lo,hi]}
def fixed(id,family):add(id,family,'locked_for_animation',notes='No independently driven ordinary-animation DOF; not a claim of zero biological micromotion.')
def held(id,family,chain='',notes=''):add(id,family,chain=chain,notes=notes or 'Individual segment mobility/independent bind not calibrated; do not apply commanded motion.')
def part(id,family,chain):add(id,family,'derived',chain=chain,notes='Driven by parent aggregate; independent input prohibited.')
# Aggregate body and paired TMJ. GUI/control profile limits below are authored, distinct from observations.
add('jaw','mandible','aggregate',{'opening_gap':mm(0,40)},['jaw.open'],'jaw',notes='Incisal separation channel. No translation-to-hinge mapping or native actor jaw segment.')
add('neck','cervical_region','aggregate',dict(flexion=d(-45,45),turn_left=d(-80,80),bend_left=d(-45,45)),['neck.sagittal','neck.frontal','neck.standard'],'neck')
add('trunk','thoracolumbar_region','aggregate',dict(flexion=d(-30,90),turn_left=d(-30,30),bend_left=d(-30,30)),['trunk.standard'],'trunk')
for side in 'LR':
 part('tmj.'+side,'temporomandibular','jaw')
 part('occiput_atlas.'+side,'atlantooccipital','neck')
 part('atlas_axis_lateral.'+side,'atlantoaxial_lateral','neck')
 for x in ('incudomallear','incudostapedial','stapes_oval_window'):
  held(x+'.'+side,'auditory_articulation',notes='Acoustic micromotion outside authoring rig.')
 for x in ('coronal','lambdoid','squamous','sphenofrontal','sphenoparietal','sphenosquamous','sphenozygomatic','zygomaticomaxillary','frontozygomatic','nasomaxillary','frontomaxillary','palatomaxillary','lacrimomaxillary'):fixed('suture.'+x+'.'+side,'craniofacial_suture')
 for arch in ('maxillary','mandibular'):
  for i in range(1,9):fixed(f'tooth.{arch}.{i}.{side}','gomphosis')
fixed('suture.sagittal','craniofacial_suture')
fixed('suture.internasal','craniofacial_suture')
fixed('suture.intermaxillary','craniofacial_suture')
fixed('suture.median_palatal','craniofacial_suture')
part('atlas_axis_median','atlantoaxial_median','neck')
levels=['C'+str(i) for i in range(2,8)]+['T'+str(i) for i in range(1,13)]+['L'+str(i) for i in range(1,6)]+['S1']
for a,b in zip(levels,levels[1:]):
 chain='neck' if a.startswith('C') else 'trunk'
 part('disc.'+a+'_'+b,'interbody',chain)
 for s in 'LR':part('facet.'+a+'_'+b+'.'+s,'zygapophyseal',chain)
for i in range(1,5):fixed(f'sacral.S{i}_S{i+1}','adult_fused_sacrum')
held('sacrococcygeal','sacrococcygeal')
held('intercoccygeal.group','intercoccygeal',notes='Variable segment number and fusion; group only.')
held('pubic_symphysis','pelvic_symphysis')
held('manubriosternal','sternal_articulation')
held('xiphisternal','sternal_articulation')
for side,j in [('R',1),('L',22)]:
 s='.'+side
 def S(name,kind):held(name+s,kind)
 S('sacroiliac','sacroiliac')
 for rib in range(1,13):
  S(f'costovertebral.{rib}','rib_head')
  if rib<=10:S(f'costotransverse.{rib}','costotransverse')
  S(f'costochondral.{rib}','costochondral')
  if rib<=7:S(f'sternocostal.{rib}','sternocostal')
 for pair in ('6_7','7_8','8_9','9_10'):S('interchondral.'+pair,'interchondral_variable')
 # Arm elevation here means combined arm-on-trunk elevation, not isolated GH motion.
 add('shoulder'+s,'shoulder_complex','aggregate',dict(flexion=d(-35,165),abduction=d(-10,165),internal_rotation=d(-65,65)),['shoulder.flexion','shoulder.rhythm'],'shoulder'+s,j,notes='One swing coordinate basis; two elevation directions are NOT two separate 165° rotations. Combined swing cone policy.')
 for x,f in [('sc','sternoclavicular'),('ac','acromioclavicular'),('scapulothoracic','functional_scapular_glide'),('glenohumeral','glenohumeral')]:part(x+s,f,'shoulder'+s)
 add('elbow'+s,'elbow_flexion','aggregate',dict(flexion=d(0,140)),['elbow.flexion','elbow.extension'],'elbow'+s,j+1)
 for x in ['humeroulnar','humeroradial']:part(x+s,x,'elbow'+s)
 add('forearm'+s,'forearm_rotation','aggregate',dict(pronation=d(-80,75)),['forearm.supination','forearm.pronation'],'forearm'+s,notes='One shared rotation through proximal and distal radioulnar joints; no independently weighted radius or ulna.')
 for x in ['proximal_radioulnar','distal_radioulnar']:part(x+s,x,'forearm'+s)
 add('wrist'+s,'wrist_complex','aggregate',dict(flexion=d(-60,54),radial_deviation=d(-40,17)),['wrist.functional'],'wrist'+s,j+2)
 for x in ['radiocarpal','midcarpal','intercarpal','pisotriquetral']:part(x+s,x,'wrist'+s)
 for digit,n in enumerate(['thumb','index','middle','ring','little']):
  ids=('cmc','mcp','ip') if not digit else ('mcp','pip','dip')
  if digit:S(n+'.cmc','finger_carpometacarpal')
  for k,t in enumerate(ids):
   rid=n+'.'+t+s
   if digit==0 and t=='cmc':
    add(rid,'thumb_cmc','authored',dict(flexion=d(-10,35),palmar_abduction=d(0,45)),bind=j+6,notes='Stylized saddle; opposition rotation and subject-specific axes not calibrated.')
   else:
    f=('finger' if digit else 'thumb')+'.'+t
    a=dict(flexion=d(*({'mcp':(-10,80),'pip':(0,95),'dip':(0,70),'ip':(0,70)}[t])))
    if t=='mcp' and digit:a['spread']=d(-12,12)
    add(rid,f,'authored',a,[f],bind=j+6+3*digit+k,notes='Visual range authored; cited task averages are not limits. Spread sign means away from avatar midline, not world X.')
 for x in ['2_3','3_4','4_5']:S('intermetacarpal.'+x,'intermetacarpal')
 add('hip'+s,'hip','authored',dict(flexion=d(-16,125),abduction=d(-20,40),internal_rotation=d(-35,30)),['hip.flexion','hip.extension'],bind=j+3)
 add('knee'+s,'knee_complex','aggregate',dict(flexion=d(0,130)),['knee.flexion','knee.extension'],'knee'+s,j+4,notes='Neutral voluntary profile deliberately forbids reverse flexion. Passive extension can exceed neutral in healthy adults. Coupled axial and sliding motion not a second free hinge.')
 for x in ['tibiofemoral','patellofemoral']:part(x+s,x,'knee'+s)
 S('tibiofibular_proximal','proximal_tibiofibular')
 S('tibiofibular_distal','distal_tibiofibular_syndesmosis')
 add('ankle'+s,'ankle_complex','aggregate',dict(dorsiflexion=d(-48,13)),['ankle.dorsiflexion','ankle.plantarflexion'],'ankle'+s,j+5,notes='Gross plantar/dorsiflexion on available shoe slot. Compound foot roll is not a calibrated talocrural angle.')
 part('talocrural'+s,'ankle_hinge','ankle'+s)
 for x in ['subtalar','talonavicular','calcaneocuboid','cuneonavicular','intercuneiform','cuneocuboid','cuboideonavicular_variable']:S(x,'hind_midfoot')
 for i in range(1,6):
  S('tarsometatarsal.'+str(i),'tarsometatarsal')
  if i>1:S('intermetatarsal.'+str(i-1)+'_'+str(i),'intermetatarsal_complex')
  toe='toe'+str(i)
  if i==1:
   add(toe+'.mtp'+s,'hallux_mtp','authored',dict(dorsiflexion=d(-12,45)),['hallux.passive'],notes='Unbound. Authored range only; no direct shoe/toe linkage.')
   S(toe+'.ip','hallux_ip')
   S(toe+'.sesamoid','hallux_sesamoid_complex')
  else:
   for x in ['mtp','pip','dip']:S(toe+'.'+x,'lesser_toe_'+x)
for side in 'LR':
 for r in ('cricothyroid','cricoarytenoid'):held(r+'.'+side,'laryngeal_cartilage',notes='Paired laryngeal cartilage joints; no phonation or independent cartilaginous rig.')
 held('uncovertebral.group.'+side,'uncovertebral',notes='Cervical uncovertebral articulations grouped; population, age and levels vary.')
 held('interosseous.forearm.'+side,'radioulnar_syndesmosis',notes='Interosseous membrane links radius and ulna; no independent voluntary coordinate.')
 held('interosseous.leg.'+side,'tibiofibular_syndesmosis',notes='Interosseous membrane links tibia and fibula; no independent voluntary coordinate.')
for side in 'LR':
 for sut in ('conchomaxillary','ethmoidomaxillary','vomeromaxillary'):
  fixed('suture.'+sut+'.'+side,'craniofacial_suture')
data=dict(schema='rugid.joint-catalogue/0.1',neutral='Adult anatomical rest except named forearm mid-pronation and numerical gait-neutral knee. Labelled local coordinates, not a world-space Euler decomposition.',coordinate_contract='Right and left share physiological signs; incisal gap positive opens; pronation positive, ankle dorsiflexion positive, shoulder/hip internal rotation positive; axial trunk and neck positive left. Inputs SI radians/metres. Stored envelopes deg/mm. Disabled gate is transparent. Unknown/fixed or derived channels cannot silently take input.',scope='Ordinary game motion only. Ranges in axes are policy, NOT measured individual maxima; no subject-specific model. Sparse profiles; absent axes are not independently drivable. Typical adult structural families, not a claim of every anatomical variant. Rib cartilage attachments, carpal/tarsal rows, craniofacial sutures and variable fusions are grouped or canonical; tooth positions include optional third molars.',sources=refs,observations=obs,joints=joints)
if __name__=='__main__':(ROOT/'joint-catalogue.json').write_text(json.dumps(data,indent=1,sort_keys=True)+'\n')
