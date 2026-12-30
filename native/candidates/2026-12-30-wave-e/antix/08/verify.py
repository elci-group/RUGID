#!/usr/bin/env python3
# Separate trace/packet/budget validator; no use of C++ planning or observation decode.
import csv,gzip,hashlib,json,struct,pathlib,collections
P=pathlib.Path(__file__).resolve().parent
def read(p):
    if p.suffix=='.gz':
        with gzip.open(p,'rt',newline='') as f:return list(csv.DictReader(f))
    with p.open(newline='') as f:return list(csv.DictReader(f))
def parse_result(p):
    s=[l for l in p.read_text().splitlines() if l.startswith(('mode=','id='))]
    assert len(s)==5,p
    return [dict(x.split('=') for x in l.split()) for l in s]
def decode(path):
    b=path.read_bytes();assert b[:4]==b'RLT3'
    n,=struct.unpack_from('<I',b,4);geo=b[8:8+n];assert geo[:4]==b'RET1'
    tick,=struct.unpack_from('<I',geo,4);pos=8+n
    field,k=struct.unpack_from('<IB',b,pos);pos+=5
    glyph=[]
    for _ in range(k):
        region,x,*values=struct.unpack_from('<Ii10B',b,pos);pos+=18
        val,conf,cov,contrast,aw,ah,facing,ink,bg,count=values
        assert region==800002 and 0<count<=35 and conf<=cov
        if val:
            assert conf>=153 and cov>=209 and contrast>=64 and ink>=2 and bg>=2
        glyph.append({'char':chr(val) if val else '?','x':x,'confidence':conf,'coverage':cov,'count':count})
    assert b[pos:]==b'\0'
    h=14695981039346656037
    for val in b:
        for x in struct.pack('<Q',val):h=((h^x)*1099511628211)&((1<<64)-1)
    word=''.join(x['char'] for x in glyph)
    outcome='success' if field==800002 and word=='OPEN' else 'failure' if field==800002 and word=='SHUT' else 'pending'
    return tick,field,glyph,word,outcome,h,b
def sha(b):return hashlib.sha256(b).hexdigest()
def ev_of(events,name,i):return [r for r in events if r['event']==name and int(r['id'])==i]
def intify(x):return {k:int(v) if v.lstrip('-').isdigit() else float(v) for k,v in x.items()}
results=[];cases=[];tr=[];obs_all=[];events_all=[];packets=[]
for m in range(5):
    D=P/f'r{m}'; head,*rr=parse_result(D/'result.txt');head=intify(head);rr=[intify(r)for r in rr]
    ticks=read(D/'ticks.csv.gz');obs=read(D/'observations.csv');events=read(D/'events.csv');budget=read(D/'budget.csv')
    expected_cap,expected_per=(16,8) if m==2 else (108,36)
    rows={i:[x for x in ticks if int(x['id'])==i] for i in range(1,5)}
    table={(int(x['id']),int(x['tick'])):x for x in ticks};assert len(table)==len(ticks)
    assert len(budget)==head['ticks']
    for k,row in enumerate(budget):
        assert int(row['tick'])==k
        assigned=[int(row[f'a{i}']) for i in range(1,5)]
        assert max(assigned)<=expected_per
        assert sum(assigned)==int(row['total'])<=expected_cap
        assert all(assigned[i-1]==int(table[(i,k)]['granted']) if (i,k) in table else assigned[i-1]==0 for i in range(1,5))
    assert sum(int(x['total']) for x in budget)==head['total_work']==sum(x['work'] for x in rr)
    assert max(int(x['total']) for x in budget)==head['max_work']
    assert len(obs)*2==head['images']
    packmap={}
    for x in obs:
        i,t=int(x['id']),int(x['tick'])
        packet=D/f'a{i}-t{t}.rlt';tick,field,glyph,word,outcome,h,b=decode(packet)
        assert tick==t and field==int(x['complete']) and len(glyph)==int(x['regions'])
        assert word==x['word'] and outcome==x['outcome'] and h==int(x['packet_hash'])
        assert (i,t) not in packmap
        packmap[i,t]=(x,b)
        packets.append({'mode':m,'agent':i,'tick':t,'packet_sha256':sha(b),'word':word,'complete':field,'regions':glyph})
    for i in range(1,5):
        a=rr[i-1];t=rows[i];assert a['id']==i
        assert [int(x['tick']) for x in t]==list(range(len(t)))
        assert all(float(x['mesh_gap'])>0 for x in t)
        assert all(y['before_key']==x['after_key'] for x,y in zip(t,t[1:]))
        assert sum(int(x['granted']) for x in t)==a['work']
        assert sum(int(x['held']) for x in t)==a['held']
        assert a['checked']==sum(int(x['forecast_hash'])!=0 for x in t)
        assert a['exact']==sum(int(x['match']) for x in t)==a['checked']
        assert a['prefix_checked']==sum(int(x['hold_forecast_key'])!=0 for x in t)
        assert a['prefix_exact']==sum(int(x['hold_match']) for x in t)
        assert all(x['forecast_hash']==x['pose_hash'] and x['match']=='1' for x in t if int(x['forecast_hash']))
        for x in t:
            if int(x['hold_forecast_key']):
                assert bool(int(x['hold_match']))==(x['hold_forecast_key']==x['after_key'])
        assert a['observations']==sum(int(x['id'])==i for x in obs)
        assert a['packet_rejects']==a['observations']*6
        starts=ev_of(events,'recovery_start',i);cancel=ev_of(events,'cancel_recovery',i)
        admissions=ev_of(events,'admission',i);holds=ev_of(events,'deadline_hold',i)
        commits=ev_of(events,'commit',i);accepted=ev_of(events,'accepted',i)
        assert len(starts)==a['recoveries']==a['old_denied']
        assert len(cancel)==a['canceled'] and len(holds)==a['timeouts']
        assert len(commits)==int(a['commit']>=0)
        for x in accepted:
            k=int(x['tick']);ob,_=packmap[(i,k)]
            assert ob['outcome']==('success' if x['value']=='1' else 'failure')
            assert x['state_key']==table[i,k]['before_key'] and x['scene_key']!='0'
        recovery_work=prefix_work=0
        for x in starts:
            start,due,gen=map(int,[x['tick'],x['due'],x['generation']])
            assert due==start+60 and x['state_key']==table[i,start]['before_key']
            assert any(y['tick']==x['tick'] and y['scene_key']==x['scene_key'] for y in accepted)
            end=[q for q in cancel+admissions+holds if int(q['generation'])==gen]
            assert len(end)==1,(m,i,x,end)
            y=end[0];stop=int(y['tick']);assert start<stop<=due and int(y['due'])==due and y['scene_key']==x['scene_key']
            if y['event']!='cancel_recovery':assert stop==due
            actual=sum(int(table[i,k]['granted']) for k in range(start,stop))
            assert actual==int(y['value']), (m,i,x,y,actual)
            assert all(int(table[i,k]['generation'])==gen and table[i,k]['held']=='1' for k in range(start,stop))
            assert all(int(table[i,k]['granted'])>0 for k in range(start,min(stop,start+2)))
            recovery_work+=actual;prefix_work+=min(60,actual)
            if y['event']=='admission':
                assert y['state_key']==table[i,due]['before_key']==table[i,due-1]['after_key']
                assert all(table[i,k]['hold_match']=='1' for k in range(start,due))
                assert any(q['tick']==y['tick'] and q['generation']==y['generation'] and q['state_key']==y['state_key'] for q in commits)
                # Last charged slot before admission; no padded work charged on commit tick.
                assert table[i,due]['granted']=='0'
                assert int(y['value'])>=60
        assert recovery_work==a['recovery_work']
        assert prefix_work==a['prefix_work'] and recovery_work-prefix_work==a['branch_work']
        assert sum(int(x['value']) for x in cancel)==a['cancelled_slots']
        assert a['work']==a['pre_work']+a['recovery_work']
        for x in commits:
            k=int(x['tick'])
            assert k==a['commit'] and x['state_key']==table[i,k]['before_key'] and int(x['value'])==a['branch']
            if int(x['generation'])==1:
                assert any(y['tick']==x['tick'] for y in accepted)
        assert (t[-1]['tick']==str(a['finish'])) if a['finish']>=0 else len(t)==158+120
    results.append({'case':head,'agents':rr})
    cases.append(rows);tr.append(ticks);obs_all.append(packmap);events_all.append(events)
# Normal direct early observations: prior native 0.3 and 0.7 physical trajectories exact.
for i in range(1,5):
    old=read(pathlib.Path('/tmp/rugid-antix-retina')/f'qualified{(i-1)%2}'/'ticks.csv')
    base=read(pathlib.Path('/tmp/rugid-antix-contingency')/f'r{(i-1)%2}'/'live.csv')
    hs=[x['pose_hash'] for x in cases[0][i]]
    assert hs==[x['pose_hash'] for x in old]==[x['pose_hash'] for x in base]
    assert results[0]['agents'][i-1]['held']==0
# All four initial source-body approaches invariant across cases.
for m in range(1,5):
    for i in range(1,5):
        assert [x['pose_hash']for x in cases[m][i][:158]]==[x['pose_hash']for x in cases[0][i][:158]]
# Parallel late recovery positive; each independent actual sign authorizes appropriate branch.
for i,out in [(1,1),(2,2)]:
    a=results[1]['agents'][i-1];assert a['commit']==248 and a['held']==90 and a['finish']>248 and a['known']==out and a['prefix_exact']==60
# Low shared budget: observed both signs, exactly 480 incremental slots each, no fabricated commit.
for i in (1,2):
    a=results[2]['agents'][i-1];assert a['commit']==-1 and a['known']==i and a['held']==120 and a['recovery_work']==480 and a['timeouts']==1
# Hidden and metadata denied agents never act in any late case; hidden word substitution invariant.
for m in range(1,5):
    for i in (3,4):
        a=results[m]['agents'][i-1];assert a['known']==0 and a['commit']==-1 and a['held']==120
        assert a['recovery_work']==0
        assert all(x['regions']=='0' for (j,_),(x,_) in obs_all[m].items() if j==i)
for t in [158,173,188,203,218,233,248,263]:
    a,b=obs_all[1][(3,t)],obs_all[3][(3,t)]
    assert a[1]==b[1] and a[0]['agent_rgb']==b[0]['agent_rgb'] and a[0]['player_rgb']!=b[0]['player_rgb']
assert [x['pose_hash'] for x in cases[1][3]]==[x['pose_hash'] for x in cases[3][3]]
# Metadata denied, exact same first input pixels as normal OPEN.
a,b=obs_all[0][(1,158)][0],obs_all[1][(4,158)][0]
assert a['agent_rgb']==b['agent_rgb'] and a['player_rgb']==b['player_rgb'] and b['regions']=='0'
# New actual SHUT observation cancels active OPEN forecast and only new revision commits.
a=results[3]['agents'][0];assert a['generation']==3 and a['canceled']==1 and a['cancelled_slots']>0 and a['commit']==263 and a['branch']>=2
assert a['held']==105 and a['known']==2
assert [x['pose_hash'] for x in cases[1][2]]==[x['pose_hash'] for x in cases[3][2]]
assert all(obs_all[1][(2,t)][1]==obs_all[3][(2,t)][1] for t in range(158,249,15))
# Explicit actual movement disturbance just before target tick: completed ticket must be discarded.
a=results[4]['agents'][0];assert a['commit']==-1 and a['held']==120 and a['timeouts']==1 and a['prefix_exact']==59 and a['prefix_checked']==60
e=events_all[4];dist=ev_of(e,'external_intent',1);mis=ev_of(e,'prefix_mismatch',1);block=ev_of(e,'deadline_guard_state',1)
assert len(dist)==len(mis)==len(block)==1 and dist[0]['tick']==mis[0]['tick']=='247' and block[0]['tick']=='248' and block[0]['value']=='1'
assert block[0]['state_key']==cases[4][1][247]['hold_forecast_key'] and block[0]['state_key']!=cases[4][1][248]['before_key']
# Reversed registration, all per-agent traces and real observer packets exact.
r=P/'replay';baseline=P/'r3'
replay_hashes={}
for f in ['ticks.csv.gz','budget.csv','events.csv','observations.csv','result.txt']+sorted(x.name for x in baseline.glob('*.rlt')):
    # Gzip producer uses fixed header; byte identity is stronger than decoded GDP.
    assert (r/f).read_bytes()==(baseline/f).read_bytes(),f
    replay_hashes[f]=sha((r/f).read_bytes())
metrics={
    'actual_live_ticks':sum(len(t) for t in tr),
    'pose_vertices':sum(a['vertices'] for z in results for a in z['agents']),
    'all_broker_slots':sum(z['case']['total_work'] for z in results),
    'late_broker_slots':sum(a['recovery_work'] for z in results for a in z['agents']),
    'hold_prefix_checks':sum(a['prefix_checked'] for z in results for a in z['agents']),
    'hold_prefix_exact':sum(a['prefix_exact'] for z in results for a in z['agents']),
    'selected_native_state_exact':sum(a['exact'] for z in results for a in z['agents']),
    'real_observations':len(packets),
    'malformed_foreign_stale_rejected':sum(a['packet_rejects'] for z in results for a in z['agents']),
    'recovery_state_guard_rejections':sum(a['state_guard_rejects'] for z in results for a in z['agents']),
    'native_frames':sum(z['case']['images'] for z in results),
    'native_texmat_samples':sum(z['case']['texmat_samples'] for z in results),
    'retina_ray_triangle_tests':sum(z['case']['ray_triangle_tests'] for z in results),
    'old_exact_states':sum(len(t) for t in cases[0].values()),
    'same_approach_checks':4*4*158,
    'hidden_packet_exact':8,
    'hidden_pose_exact':len(cases[1][3]),
    'min_body_clearance_m':min(float(x['mesh_gap']) for t in tr for x in t),
    'case_results':results,'packet_receipts':packets,'reverse_registration_replay_hashes':replay_hashes,
}
(P/'qualification.json').write_text(json.dumps(metrics,indent=2)+'\n')
print(json.dumps({k:v for k,v in metrics.items() if k not in ('packet_receipts','case_results','reverse_registration_replay_hashes')},indent=2))
