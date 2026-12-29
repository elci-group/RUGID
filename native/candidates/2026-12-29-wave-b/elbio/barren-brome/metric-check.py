import json
a=json.load(open('organ-manifest.json'))
checks=0;summary={}
def check(name,values,low,high):
 global checks
 values=list(values);assert values and all(low<=x<=high for x in values),(name,min(values),max(values));checks+=len(values);summary[name]={'n':len(values),'min_m':min(values),'max_m':max(values),'source_range_m':[low,high]}
check('culm_arc',[h['length_m'] for h in a['culms']],.25,.55)
check('leaf_authoring_nominal',[x['nominal_lamina_length_m'] for x in a['leaves']],.06,.25)
check('leaf_width',[x['blade_width_m'] for x in a['leaves']],.002,.006)
check('ligule_nominal',[x['ligule_length_m'] for x in a['leaves']],.0015,.0025)
check('panicle_axis_arc',[h['axis_length_m'] for h in a['heads']],.15,.20)
check('spikelet_axial_approx',[h['axial_extent_proxy_m'] for h in a['spikelets']],.035,.065)
check('lower_glume_nominal',[h['glume_lengths_m'][0] for h in a['spikelets']],.008,.0125)
check('upper_glume_nominal',[h['glume_lengths_m'][1] for h in a['spikelets']],.0125,.016)
check('lemma_nominal',[x for h in a['spikelets'] for x in h['lemma_lengths_m']],.014,.020)
check('awn_nominal',[x for h in a['spikelets'] for x in h['awn_lengths_m']],.015,.030)
for h in a['spikelets']:
 assert 4<=h['florets']<=14 and len(h['lemma_lengths_m'])==len(h['awn_lengths_m'])==h['florets'];checks+=1
for h in a['heads']:
 for b in h['branches']:
  assert b['spikelet_count'] in (1,2,3) and b['length_m']>max(x['axial_extent_proxy_m'] for x in a['spikelets']);checks+=1
assert a['spikelet_count']==30 and a['florets']==a['awns']==201 and a['leaf_count']==17
print(checks,summary)
json.dump({'checks':checks,'summary':summary,'scope':'Authoring nominal lengths and generated centerline arc checks against Flora of NZ / VicFlora, spikelet extent estimated axially incl awns; no photogrammetric specimen scale or exact fresh mesh bounds for individual organ dimensions. Independent native fresh master audit separate.'},open('metric-check.json','w'),indent=2)
