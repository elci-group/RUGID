#!/usr/bin/env python3
import csv, pathlib, json, re, hashlib, sys
D=pathlib.Path(sys.argv[1]) if len(sys.argv)>1 else pathlib.Path('.')
def log(name):
 return dict(re.findall(r'(\w+)=([^\s]+)',(D/name).read_text()))
def rows(i):
 return list(csv.DictReader((D/f'trace-{i}.csv').open()))
opaque,reveal,mutant=[rows(i) for i in range(3)]
assert len(opaque)==len(reveal)==len(mutant)==650
assert (D/'trace-0.csv').read_bytes()==(D/'trace-2.csv').read_bytes()
assert opaque[:120]==reveal[:120]
assert all(x['blue_visible']=='0' and x['visible_token']=='0' and float(x['desired_speed'])==0 and float(x['root_z'])==0 and float(x['root_x'])==0 for x in opaque)
assert all(x['panel_open']=='0' for x in reveal[:120])
assert reveal[120]['panel_open']=='1' and reveal[120]['blue_visible']=='1' and int(reveal[120]['blue_samples'])>=3 and float(reveal[120]['confidence'])>=.55 and float(reveal[120]['desired_speed'])>0
assert all(float(x['min_clearance'])>0 for seq in [opaque,reveal,mutant] for x in seq)
assert all(float(x['desired_speed'])==0 for x in reveal[520:])
assert reveal[-1]['blue_visible']=='1'
for line in (D/'first-traces.sha256').read_text().splitlines():
 h,n=line.split();assert hashlib.sha256((D/n).read_bytes()).hexdigest()==h
records=[log(n) for n in ['opaque.log','reveal.log','hidden-mutation.log']]
assert all(r['AABB_overlap']=='0' and r['rejected']=='0' and float(r['planted_slip_m'])==0 for r in records)
assert records[0]['frame_digest_sum']==records[2]['frame_digest_sum']!=records[1]['frame_digest_sum']
cap=log('capture.log');assert all(cap[k]==records[1][k] for k in ['frame_digest_sum','observation_rays','native_vertices','first_blue_observation','first_approach_command','arrival_hold'])
assert int(cap['exact_input_images'])>0 and int(cap['input_rgb_bytes'])==int(cap['exact_input_images'])*1280*720*3
assert int(cap['exact_input_pixel_samples'])==int(cap['exact_input_images'])*311
for t in [116,120,360]:
 d=json.loads((D/f'native-inf-{t}.json').read_text());assert d['tick']==t and d['sampled_rays']==311
 assert any(p['surface']==3 for p in d['observations'])==(t>=120)
a=json.loads((D/'inf-opaque.json').read_text());assert not any(o['surface']==3 for o in a['observations'])
b=json.loads((D/'inf-clear.json').read_text());assert any(o['surface']==3 for o in b['observations'])
head=(D/'headless-final.log').read_text();assert 'independent_triangle_oracle rays=32004 matched=32004' in head and 'exact_decode_and_context=1' in head and 'thin_off_grid_unknown=1' in head and 'beyond_range_unknown=1' in head and 'low_transmission_hidden_invariance=1' in head
print(json.dumps({'scope':'native ordinary visual object approach, not biological optics/full title','native_poses':sum(int(r['native_poses']) for r in records),'native_vertices':sum(int(r['native_vertices']) for r in records),'headless_scene_rays':sum(int(r['observation_rays']) for r in records),'opaque_and_hidden_mutation_traces_exact':True,'prereveal_trace_exact':True,'native_replay':cap,'native_controls':records,'raw_review_image_pixels_checked':int(cap['input_rgb_bytes'])//3,'ray_record_frames':240,'native_packet_witnesses':[116,120,360],'headless_test_log':head},indent=2))
