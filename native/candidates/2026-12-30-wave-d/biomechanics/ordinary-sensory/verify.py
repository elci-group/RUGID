import hashlib,sys,json,pathlib,collections
P=pathlib.Path
d=json.loads(P('sensory-map.json').read_text())
q=P(sys.argv[1]);c=json.loads(q.read_text())
b=json.loads(P(sys.argv[2]).read_text())
N=0
def check(x):
 global N
 assert x;N+=1
check(d['catalogue_sha256']==hashlib.sha256(q.read_bytes()).hexdigest())
check(d['records'].keys()==c['joints'].keys())
for k,x in d['channels'].items():
 check(x['kind'] in ('afferent','efferent','context'))
 check(set(x['evidence'])<=set(d['sources']))
 check(x['status']!='source_informed_proxy' or bool(x['evidence']))
 check(x['adapter'] and x['pathway'])
for k,x in d['records'].items():
 a=c['joints'][k]
 check(x['native_slot']==a['native_slot'])
 if x['status']=='direct':
  check(a['control'] in ('authored','aggregate'))
  check(x['owner'] is None and bool(x['sense']) and bool(x['motor']))
  check(all(d['channels'][i]['kind'] in ('afferent','context') for i in x['sense']))
  check(all(d['channels'][i]['kind']=='efferent' for i in x['motor']))
  if k.endswith(('.L','.R')):
   for ch in x['sense']+x['motor']:
    check(not ch.endswith(('.R','.L')) or ch[-1]==k[-1])
 elif x['status']=='derived':
  check(a['control']=='derived')
  check(x['owner']==a['ownership'])
  o=d['records'][x['owner']]
  check(o['status']=='direct')
  check(not x['sense'] and not x['motor'])
 else:
  check(a['control'] in ('hold','locked_for_animation'))
  check(not x['sense'] and not x['motor'] and x['owner'] is None)
 if x['native_slot'] is not None:
  check(b['native_slot_by_joint'][k]==x['native_slot'])
  check(x['status']=='direct')
for s in 'LR':
 for j in ('hip','knee','ankle'):
  ch=d['records'][j+'.'+s]['sense']
  check('foot.contact.'+s in ch and 'vision.terrain' in ch and 'vestibular.orientation' in ch)
check(d['records']['jaw']['motor']==['jaw.motion'])
check(sorted(x['native_slot'] for x in d['records'].values() if x['native_slot'] is not None)==list(range(1,43)))
try:
 import jsonschema
except ImportError:schema='NOT_RUN'
else:
 spec=json.loads(P('sensory-map.schema.json').read_text());jsonschema.Draft202012Validator.check_schema(spec);jsonschema.validate(d,spec);schema='PASS'
counts=dict(collections.Counter(x['status'] for x in d['records'].values()))
print(json.dumps(dict(assertions=N,status='PASS',records=len(d['records']),counts=counts,channels=len(d['channels']),sources=len(d['sources']),schema_validation=schema,native_slots=42,geometric_nerve_models=0),sort_keys=True))
