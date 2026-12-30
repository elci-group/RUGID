import csv,pathlib,re,json,math
p=pathlib.Path(__file__).parent
def read(path):return list(csv.DictReader(path.open()))
def s(path):return dict(re.findall(r'(\w+)=([^ ]+)',path.read_text().splitlines()[-1]))
traces={};branches={};reports=[]
for n in (0,1,7,8):
 a=read(p/f'r{n}/live.csv');b=read(p/f'r{n}/branches.csv');r=s(p/f'r{n}/run.log');traces[n]=a;branches[n]=b
 assert int(r['finish'])==len(a)-1 and int(r['hold_ticks'])==0 and int(r['exact'])==1
 assert int(r['branch_tick'])==158 and min(float(x['mesh_gap']) for x in a)>0
 assert all(abs(float(x['load0'])+float(x['load1'])-735)<1e-5 for x in a)
 assert all(not (x['planted0']=='0' and x['planted1']=='0') for x in a)
 assert all(x['forecast_state']==x['pose_hash'] and x['forecast_match']=='1' for x in a[158:])
 assert max(int(x['ready_tick']) for x in b)<158
 assert all(x['trigger_state']==a[157]['pose_hash'] for x in b)
 assert len([x for x in a if float(x['arm0'])>.55 and float(x['arm1'])>.55 and float(x['speed'])>.2])==int(r['dual_active'])
 assert int(r['all_concurrent'])==sum(float(x['arm0'])>.55 and float(x['arm1'])>.55 and float(x['speed'])>.2 and abs(float(x['head_yaw']))+abs(float(x['head_pitch']))>.05 and abs(float(x['eye_yaw']))+abs(float(x['eye_pitch']))>.05 for x in a)
 if n in (0,1):
  assert int(r['completed_inspect'])==int(r['completed_gesture'])==2
  assert int(r['eye_changed'])==834 and int(r['non_eye_changed'])==0
  assert int(r['finger_left_vertices'])>0 and int(r['finger_right_vertices'])>0 and int(r['finger_non_target'])==0
  assert int(r['all_concurrent'])>85 and float(r['wrist_distance_error'])<1e-5
 if n==8:assert r['completed_inspect']=='0' and r['completed_gesture']=='2' and r['max_eye']=='0' and r['max_head']=='0'
 if n==7:assert r['dual_active']=='0'
 reports.append(dict(mode=n,executed=len(a),branch=int(r['branch']),forecast_ticks=int(r['forecast_ticks_exact']),dual_active=int(r['dual_active']),all_concurrent=int(r['all_concurrent']),completed_inspect=int(r['completed_inspect']),completed_gesture=int(r['completed_gesture']),min_allowance=min(float(x['allowance']) for x in a),max_posture_rad=float(r['max_posture']),max_head_rad=float(r['max_head']),max_eye_rad=float(r['max_eye']),finger_left=int(r['finger_left_vertices']),finger_right=int(r['finger_right_vertices']),eye_changed=int(r['eye_changed']),mesh_vertices=int(r['mesh_vertices']),max_wrist_distance_error_m=float(r['wrist_distance_error']),min_mesh_gap_m=float(r['min_mesh_gap'])))
assert [x['pose_hash'] for x in traces[0][:158]]==[x['pose_hash'] for x in traces[1][:158]]
assert branches[0]==branches[1]
assert reports[0]['branch']==0 and reports[1]['branch']==3
base=read(pathlib.Path('/tmp/rugid-antix-contingency/r0/live.csv'));off=traces[7]
assert len(base)==len(off)
for a,b in zip(base,off):
 assert a['pose_hash']==b['pose_hash'] and a['branch_hash']==b['branch_hash']
print(json.dumps(dict(runs=reports,executed_ticks=sum(x['executed'] for x in reports),exact_forecast_ticks=sum(x['forecast_ticks'] for x in reports),total_concurrent_ticks=sum(x['all_concurrent'] for x in reports),mesh_vertices=sum(x['mesh_vertices'] for x in reports),baseline_optout_ticks=len(off),checks=['original 0.3 movement/branch hash exact when disabled','success/failure approach exact and both routes precomputed','native forecast and actual combined motor state exact','source eye/finger A/B unchanged outside ownership','stance supports conserve 735 N','denied gaze cannot complete inspection; opposite hand can still complete gesture']),indent=2))
