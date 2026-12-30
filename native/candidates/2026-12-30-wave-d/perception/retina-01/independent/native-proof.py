import csv,json,math,hashlib
from pathlib import Path
p=Path('/tmp/rugid-retina-astra')
f=[(p/f'trace-{i}.csv').read_bytes() for i in range(3)]
assert f[0]==f[2], 'hidden mutation changed visible trace'
a=[list(csv.DictReader(x.decode().splitlines())) for x in f]
assert len(a[0])==len(a[1])==650
assert all(v['blue_visible']=='0' and float(v['desired_speed'])==0 and float(v['root_speed'])==0 for v in a[0])
pre=[v for v in a[1] if int(v['tick'])<120]
assert all(v['blue_visible']=='0' and float(v['desired_speed'])==0 and float(v['root_speed'])==0 for v in pre)
assert next(int(v['tick']) for v in a[1] if v['blue_visible']=='1')==120
assert next(int(v['tick']) for v in a[1] if float(v['desired_speed'])>0)==120
assert min(float(v['min_clearance']) for v in a[1])>.46
# The no-reveal and reveal runs are indistinguishable before the event.
assert all(x==y for x,y in zip(a[0][:120],a[1][:120]))
last=a[1][-1]
assert float(last['root_z'])>3.3 and float(last['root_speed'])==0
out={'blocked_mutated_trace_exact_sha256':hashlib.sha256(f[0]).hexdigest(),'pre_event_exact_ticks':120,'first_observed_and_command_tick':120,'blocked_displacement_m':0,'revealed_final_position_m':[float(last['root_x']),float(last['root_z'])],'revealed_min_clearance_m':min(float(v['min_clearance']) for v in a[1]),'native_ticks_per_variant':650}
json.dump(out,open('native-proof.json','w'),indent=2);print(out)
