import numpy as np,json,glob,os
D='/tmp/rugid-mixed-course'
R={}
for f in sorted(glob.glob(D+'/trace-*.csv')+glob.glob(D+'/qa/trace-*.csv')):
 try:
  a=np.genfromtxt(f,delimiter=',',names=True)
  if len(a)<1000 or a['z'][-1]<15.9: continue
  root=np.stack([a['x'],a['y'],a['z']],axis=1)
  delta=np.linalg.norm(np.diff(root,axis=0),axis=1)
  gate=np.flatnonzero(a['gate_retract']>1e-9)
  complete=np.flatnonzero(a['phase']==3)
  hold=np.flatnonzero((a['phase']==1)|(a['phase']==2))
  idx=np.flatnonzero((a['contact0']==1)&(a['contact1']==1)&(a['aim0']>.9999)&(a['aim1']>.9999))
  assert len(gate)>0 and len(complete)>0 and len(idx)>0 and idx[0]<gate[0]<complete[0]
  assert np.max(delta)<.02 and np.max(a['rejected'])==0
  # exact planted foot anchors while the whole actor is stationary at the station
  footmax=[]
  for k in (0,1):
   foot=np.stack([a[f'foot{k}x'],a[f'foot{k}y'],a[f'foot{k}z']],axis=1);pl=a[f'planted{k}']>0
   footmax.append(float(np.max(np.linalg.norm(np.diff(foot,axis=0),axis=1)[pl[:-1]&pl[1:]])))
  station_displacement=np.max(np.linalg.norm(root[hold]-root[hold[0]],axis=1))
  key=np.stack([a['keyx'],a['keyy'],a['keyz']],axis=1)
  key_shift=np.ptp(key[hold],axis=0)
  R[os.path.basename(f)]={'samples':len(a),'start':root[0].tolist(),'finish':root[-1].tolist(),'max_elevation':float(root[:,1].max()),'range_lateral':float(np.ptp(root[:,0])),'max_root_tick_delta':float(max(delta)),'planted_anchor_drift':footmax,'station_root_drift':float(station_displacement),'first_bilateral_contact_tick':int(idx[0]),'first_gate_motion_tick':int(gate[0]),'gate_open_resume_tick':int(complete[0]),'parcel_motion_span_xyz_m':key_shift.tolist(),'max_reported_sampled_penetration_m':float(max(a['penetration'])),'rejected':int(max(a['rejected']))}
 except Exception as e:print(f,e)
json.dump(R,open('independent-results.json','w'),indent=2)
print(json.dumps(R,indent=2))
