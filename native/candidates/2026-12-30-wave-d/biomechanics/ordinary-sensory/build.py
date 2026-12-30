"""Functional, healthy ordinary locomotor signal catalogue; no nerve paths or anatomy geometry."""
import pathlib,sys,json,hashlib
P=pathlib.Path
cat=P(sys.argv[1]);output=P(sys.argv[2]);db=json.loads(cat.read_text())
S={
'vest':dict(url='https://pubmed.ncbi.nlm.nih.gov/10358131/',finding='Healthy walking path estimates depend on vestibular input, alongside visual and other information. No neural stimulation model used.'),
'head_gaze':dict(url='https://pubmed.ncbi.nlm.nih.gov/11710455/',finding='During ordinary walking and turning, gaze and head orientation are coordinated with body trajectory.'),
'vision':dict(url='https://pubmed.ncbi.nlm.nih.gov/16179363/',finding='Contemporaneous visual information contributes to foot trajectory correction during swing in a targeted step. Not a guarantee of reaction to invisible terrain.'),
'proprio':dict(url='https://pubmed.ncbi.nlm.nih.gov/11880899/',finding='Muscle-spindle-related information contributes to phase-dependent coordination of moving limbs.'),
'sole':dict(url='https://pubmed.ncbi.nlm.nih.gov/11826182/',finding='Plantar mechanoreceptors distributed across the sole respond to contact; unloaded observations are not contact force measurements.'),
'phase_contact':dict(url='https://pubmed.ncbi.nlm.nih.gov/25202452/',finding='Functional foot feedback depends on movement phase and can affect normal limb loading and foot placement.'),
'arm':dict(url='https://pubmed.ncbi.nlm.nih.gov/19181900/',finding='Arm swing contributes to upper-body rotational dynamics; motion is mechanically coupled to trunk and lower-body activity, not independently driven as a fixed pose.'),
'hand':dict(url='https://pubmed.ncbi.nlm.nih.gov/35020504/',finding='Healthy subjects perceive finger movement and posture; passive measurements distinguish proprioceptive sensing from active command.'),
}
C={}
def ch(key,kind,region,pathway,value,phase,role,refs,adapter,status='source_informed_proxy'):
 C[key]=dict(kind=kind,region=region,pathway=pathway,value=value,phase=phase,role=role,evidence=list(refs),adapter=adapter,status=status)
def control(key,region,role,adapter='MotorIntent'):
 ch(key,'efferent',region,'supraspinal and spinal motor-command abstraction','bounded caller-authorized local pose target','phase appropriate',role,[],adapter,'authored_proxy')
ch('vision.terrain','afferent','eyes/head','visual (optic) pathway and central scene interpretation','visible sampled terrain geometry; confidence and timestamp','forecast or swing','Estimate intended ordinary foot placement from visible environment.',('vision',),'ForecastVision')
ch('vestibular.orientation','afferent','head','vestibular pathway and central head orientation estimate','orientation and angular motion in a named frame','all gait phases','Estimate head and balance orientation; stabilize gaze and normal walking.',('vest','head_gaze'),'HeadOrientation')
ch('cns.phase_and_intent','context','whole body','central phase and voluntary intention abstraction','gait phase, walking intent, expected contact','all gait phases','Blend feed-forward intent with available observed state. Not a real neural circuit.',('proprio','phase_contact'),'MotorIntent','authored_proxy')
ch('neck.proprio','afferent','neck/head','cervical somatic sensory pathway','caller-supplied relative pose and velocity','all gait phases','Coordinate head motion and gaze relative to torso.',('head_gaze',),'HeadOrientation')
ch('trunk.proprio','afferent','torso/pelvis','trunk somatic sensory pathways','caller-supplied trunk orientation and angular motion','all gait phases','Provide frame for natural posture and leg/arm coordination.',('head_gaze','arm'),'TorsoOrientation')
control('neck.drive','neck/head','Command natural bounded head pose without claiming individual vertebral actuation.')
control('trunk.drive','trunk','Command bounded torso posture; no individual vertebral controller.')
ch('jaw.proprio','afferent','jaw','cranial somatic sensory abstraction','incisal-gap position estimate','independent of gait','Optional ordinary mouth movement channel; no independently calibrated TMJ channels.',(),'JointPoseVelocity','authored_proxy')
control('jaw.motion','jaw','Optional normal mouth movement only, independent of walking.')
for s in 'LR':
 def n(k):return k+'.'+s
 r='left' if s=='L' else 'right'
 ch(n('leg.pose'),'afferent',r+' lower limb','lumbosacral somatic sensory / proprioceptive pathways','anatomical joint angle/rate estimates in SI','all gait phases','Monitor local pose plausibility and phase to guide ordinary stride.',('proprio',),'JointPoseVelocity')
 ch(n('leg.load'),'afferent',r+' lower limb','somatic load/proprioceptive feedback abstraction','caller-provided stance load and support estimate; not direct neural reading','stance/transfer','Reconcile load sharing and current support; do not fabricate contact in swing.',('phase_contact',),'PlantarLoadContact')
 ch(n('foot.contact'),'afferent',r+' sole and foot','plantar somatic cutaneous pathway','contact confidence and distribution on current supporting sole','only when actually observed','Estimate heel-to-toe roll, surface contact and ordinary support adjustment.',('sole','phase_contact'),'PlantarLoadContact')
 control(n('leg.drive'),r+' hip, knee, ankle and foot','Ordinary signed motion command and target correction as permitted by joints.')
 ch(n('arm.pose'),'afferent',r+' upper limb','upper-limb somatic proprioceptive pathways','joint pose and rate estimates','all gait phases','Monitor ordinary shoulder/arm motion coordinated with torso.',('arm',),'JointPoseVelocity')
 control(n('arm.drive'),r+' arm','Permit bounded natural arm swing/reaching or relaxation dependent on central intent.')
 ch(n('hand.contact'),'afferent',r+' hand/digits','upper-limb somatic touch abstraction','observed object contact in game; not neural measurements','only when actually observed','Coordinate ordinary touching and contact; not used for balance unless caller has verified support.',('hand',),'ObservedTerrain','authored_proxy')
 ch(n('hand.pose'),'afferent',r+' hand/digits','upper-limb finger proprioceptive abstraction','joint angle/rate estimates','optional hand movement','Permit natural relaxed finger posture and ordinary manipulative actions.',('hand',),'JointPoseVelocity')
 control(n('hand.drive'),r+' hand/digits','Permit bounded natural finger pose; no fictitious independent tissue actuation.')
M={}
def put(k,st,sense=(),motor=(),owner=None):
 M[k]=dict(status=st,sense=list(sense),motor=list(motor),owner=owner,native_slot=db['joints'][k]['native_slot'])
for k,v in db['joints'].items():
 if v['control'] in ('authored','aggregate'):
  st='direct'
  if k=='jaw':put(k,st,['jaw.proprio'],['jaw.motion'])
  elif k=='neck':put(k,st,['vision.terrain','vestibular.orientation','neck.proprio'],['neck.drive'])
  elif k=='trunk':put(k,st,['vestibular.orientation','trunk.proprio','cns.phase_and_intent'],['trunk.drive'])
  else:
   name,s=k.rsplit('.',1)
   def n(a):return a+'.'+s
   if name in ('hip','knee','ankle') or name.startswith('toe'):
    put(k,st,[n('leg.pose'),n('leg.load'),n('foot.contact'),'vision.terrain','vestibular.orientation','trunk.proprio','cns.phase_and_intent'],[n('leg.drive')])
   elif name in ('shoulder','elbow','forearm','wrist'):
    put(k,st,[n('arm.pose'),'trunk.proprio','cns.phase_and_intent'],[n('arm.drive')])
   else:put(k,st,[n('hand.pose'),n('hand.contact'),'cns.phase_and_intent'],[n('hand.drive')])
 elif v['control']=='derived':put(k,'derived',owner=v['ownership'])
 else:put(k,'hold')
result=dict(schema='rugid.ordinary-sensory-map/0.1',catalogue_sha256=hashlib.sha256(cat.read_bytes()).hexdigest(),purpose='Functional mapping for normal animation, posture, natural stride and healthy ordinary coordination. No geometric nerve mesh, nerve localization, real neural current/impulses or diagnostic model. Direct denotes API mapping, not implemented driver or individually measured peripheral innervation. Derived owners share a single command; hold has no independent control.',quality_contract='Optional signals carry known:boolean, confidence:[0,1], age_seconds>=0 and a typed value in the agreed locomotor frame. Unknown or stale data is not upgraded to truth. No fabricated sensory sample, no universal neural thresholds. Callers gate actual observations by contact/visibility and known state. Keep forecast distinct from actual support. Ordinary body mechanics and joint policy remain authoritative.',sources=S,channels=C,records=M)
output.write_text(json.dumps(result,sort_keys=True,indent=1)+'\n')
