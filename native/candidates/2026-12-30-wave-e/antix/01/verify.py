import csv,json,struct,pathlib,math,re
P=pathlib.Path(__file__).parent
F=['x','y','z','vx','vy','vz','yaw','pelvis','phase','dual','motion_weight','foot0x','foot0y','foot0z','foot1x','foot1y','foot1z']
I=['steps','blocked_ticks','limited_ticks','swing','planted0','planted1','rejected']
MASK=(1<<64)-1
def hashit(h,buf):
    for b in buf:h=((h^b)*1099511628211)&MASK
    return h
def read(p):return list(csv.DictReader(p.open()))
results=[]
ars=[];prs=[]
for m in range(11):
    a=read(P/f'r{m}/actual.csv');p=read(P/f'r{m}/estimates.csv')
    ars.append(a);prs.append(p)
    old=None
    for r in a:
        if old!=r['version']:h=14695981039346656037;old=r['version']
        for k in F:h=hashit(h,struct.pack('<d',float(r[k])))
        for k in I:h=hashit(h,struct.pack('<Q',int(r[k])+(k=='swing')))
        assert h==int(r['actual_trace']),(m,r['tick'],h,r['actual_trace'])
        assert float(r['mesh_clearance'])>0
    summary=(P/f'r{m}/run.log').read_text().splitlines()[-1]
    d=dict(re.findall(r'(\w+)=([^ ]+)',summary))
    assert int(d['ticks'])==len(a)
    assert sum(int(r['ticks']) for r in p if r['version']=='1')<=2400
    for v in set(r['version'] for r in p):
        q=[r for r in p if r['version']==v]
        assert len(q)==2
        assert sum(int(r['ticks']) for r in q)==int(q[0]['total_budget'])
        assert q[0]['total_budget']==q[1]['total_budget']
    expected=m in (0,1,2,4,9)
    assert int(d['complete'])==expected
    if expected:
        assert d['match']=='1'
        last=a[-1];q=next(r for r in p if r['version']==last['version'] and r['candidate']==last['candidate'])
        assert last['actual_trace']==q['trace'] and q['status']=='feasible'
        assert math.hypot(float(last['x']),6.2-float(last['z']))<.15
    results.append({'mode':m,'ticks':len(a),'projected_steps':sum(int(r['ticks']) for r in p),'choice':p[0]['choice'],'result':d['actual'],'finished':expected,'exact_selected_replay':d['match']=='1','minimum_native_mesh_clearance_m':min(float(r['mesh_clearance']) for r in a),'mesh_vertices':int(d['mesh_vertices'])})
assert ars[0]==ars[9] and prs[0]==prs[9]
assert prs[0]==prs[10] and prs[0]==[r for r in prs[7] if r['version']=='1']
assert prs[0]==[r for r in prs[4] if r['version']=='1']
assert ars[0][:15]==ars[4][:15]
assert ars[3]==ars[5]
assert prs[6][0]['status']==prs[6][1]['status']=='horizon'
assert prs[8][0]['status']==prs[8][1]['status']=='blocked'
assert int(prs[4][-1]['choice'])==0 and int(prs[4][0]['choice'])==1
print(json.dumps({'runs':results,'total_executed_ticks':sum(r['ticks'] for r in results),'total_proposal_ticks':sum(r['projected_steps'] for r in results),'native_mesh_vertices':sum(r['mesh_vertices'] for r in results),'checks':['Independent canonical bitwise FNV recomputation from CSV state fields','All accepted mesh AABB clearances positive','Exact reversed projection ordering','Hidden terrain substitution leaves initial estimates exactly unchanged','Identical prefix before observed cue','Urgent bypass exact to disabled mode','Unknown/horizon and both-blocked hold','Stable terrain chosen branch replay exact']},indent=2))
