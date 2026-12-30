#!/usr/bin/env python3
"""Independent replay, raw shoe/plate, ticket and binary observation checks."""
import csv,gzip,hashlib,json,math,pathlib,struct,sys
from collections import defaultdict
from itertools import groupby
P=pathlib.Path(__file__).resolve().parent
def rows(f):
    op=gzip.open if f.suffix=='.gz' else open
    with op(f,'rt',newline='') as fp:return list(csv.DictReader(fp))
def sha(b):return hashlib.sha256(b).hexdigest()
def decomp(f):return gzip.decompress(f.read_bytes()) if f.suffix=='.gz' else f.read_bytes()
def parse(f):
    b=f.read_bytes();assert b[:4]==b'RLT3'; n,=struct.unpack_from('<I',b,4)
    geo=b[8:8+n];assert geo[:4]==b'RET1';tick,=struct.unpack_from('<I',geo,4)
    q=8+n;field,N=struct.unpack_from('<IB',b,q);q+=5;word=''
    for i in range(N):
        surf,x,val,conf,cover,contrast,w,h,facing,ink,bg,count=struct.unpack_from('<Ii10B',b,q);q+=18
        assert surf==800002 and 0<count<=35
        if val:assert conf>=153 and cover>=209 and contrast>=64 and min(ink,bg)>=2
        word+=chr(val) if val else '?'
    assert b[q:]==b'\0';return tick,field,word
def lookup(t,k):return t[int(k)]
def project(t):
    return sha(''.join(r['pose_hash']+','+r['after_key']+'\n' for r in t).encode())
def forid(t,i):return [x for x in t if int(x['id'])==i]
def counts(q):
    rr=[x for x in q.splitlines() if x.startswith('id=')]
    return [{k:(float(v) if k=='gap' else int(v)) for k,v in [f.split('=') for f in line.split()]} for line in rr]
def check_case(m,d):
    tr=rows(d/'ticks.csv.gz');ct=rows(d/'contact.csv');wa=rows(d/'watch.csv');ev=rows(d/'events.csv')
    raws=rows(d/'support.csv.gz');result=counts((d/'result.txt').read_text())
    assert len(result)==2;out={}
    keyed=[forid(tr,i) for i in [1,3]];budget=defaultdict(int)
    for i,r,t in zip([1,3],result,keyed):
        assert [int(x['tick']) for x in t]==list(range(len(t)))
        assert all(a['after_key']==b['before_key'] for a,b in zip(t,t[1:]))
        assert all(float(x['mesh_gap'])>0 for x in t)
        assert all(int(x['granted'])<=36 for x in t)
        for x in t:budget[int(x['tick'])]+=int(x['granted'])
        assert sum(int(x['held']) for x in t)==r['holds']
        assert all(x['forecast_hash']==x['pose_hash'] and x['match']=='1' for x in t if int(x['forecast_hash']))
        assert sum(bool(int(x['forecast_hash'])) for x in t)==r['checked']
        assert int(t[157]['branch'])==-1 and t[158]['branch']=='1'
        assert r['first']==158
        for w in forid(wa,i):
            k=int(w['tick']);tick,field,word=parse(d/f'watch-{i}-{k}.rlt');assert k==tick
            assert word==w['word'];o='success' if field and word=='OPEN' else 'failure' if field and word=='SHUT' else 'pending'
            assert w['outcome']==o
        if i==3 or m in [0,1,6]:
            assert r['finish']==910 and r['revoke']==r['latch']==-1 and r['holds']==0 and r['lane']==1
        else:
            assert (r['latch'],r['revoke'])==(176,178)
            assert all(x['branch']=='1' for x in t[158:178])
            assert t[177]['after_key']==t[178]['before_key']
            if m==2:
                assert r['commit']==238 and r['finish']==987 and r['lane']==2 and r['holds']==60 and r['prefix']==60
                assert all(x['held']=='1' and x['hold_forecast_key']==x['after_key'] and x['hold_match']=='1' for x in t[178:238])
                assert all(x['branch']=='2' for x in t[238:]);assert min(float(x['x']) for x in t[238:])<-.95
                ae=next(x for x in forid(ev,i) if x['event']=='admission')
                assert ae['state_key']==t[238]['before_key'] and ae['due']=='238'
                assert r['recovery_slots']==sum(int(x['granted']) for x in t[178:238])==int(ae['value'])
            else:
                assert (r['finish'],r['commit'],r['holds'],r['lane'])==(-1,-1,120,-1)
                assert len(t)==298 and all(x['held']=='1' and x['granted']=='0' for x in t[178:])
        out[i]={**r,'pose_and_accepted_trace':project(t)}
    assert max(budget.values())<=48
    # Fully independent reduction of original source geometry at 14 consecutive ticks.
    cc={int(r['tick']):r for r in forid(ct,1)}
    for (tt,kk),group in groupby(raws,key=lambda x:(int(x['tick']),int(x['side']))):
        row=cc[tt];vs=near=cells=0;q=[];cx=1.65 if m==1 else 0
        for g in group:
            x,y,z,h,F=map(float,[g[i] for i in ['x','y','z','gap','force']]);inside=abs(x-cx)<=.42 and abs(z-2.25)<=.21
            if g['kind']=='v':
                ground=-.005<=y<=.004;near+=ground;vs+=ground and inside
            elif inside and row[f'plant{kk}']=='1' and F>1e-8 and -.005<=h<=.012:q.append(F);cells+=1
        assert (vs,near,cells)==tuple(int(row[f'{col}{kk}']) for col in ['in','near','cells'])
        assert math.isclose(math.fsum(q),float(row[f'plate{kk}']),abs_tol=1e-8)
    for i in [1,3]:
        streak=0;latch=-1
        for x in forid(ct,i):
            k=int(x['tick']);signal=any(float(x[f'plate{s}'])>=(800. if i==1 and m==6 else 90.) and int(x[f'in{s}'])>=3 for s in [0,1])
            streak=streak+1 if signal else 0
            if i==1 and m!=0 and latch<0 and streak>=3:latch=k
            assert streak==int(x['streak']) and latch==int(x['latched'])
    return out,keyed,wa,len(raws),max(budget.values())
def main():
    cs=[];case={}
    for m in range(7):
        o,t,w,n,cap=check_case(m,P/f'r{m}');cs.append((o,t,w));case[str(m)]={'bays':o,'raw_support_rows':n,'peak_worker_slots':cap}
    reference=cs[0][0][1]['pose_and_accepted_trace']
    assert all(cs[m][0][3]['pose_and_accepted_trace']==reference for m in range(7))
    assert all(cs[m][0][1]['pose_and_accepted_trace']==reference for m in [0,1,6])
    assert project(cs[2][1][0][:178])==project(cs[0][1][0][:178])
    hidden=cs[3][0][1]['pose_and_accepted_trace'];assert hidden==cs[4][0][1]['pose_and_accepted_trace']==cs[5][0][1]['pose_and_accepted_trace']
    def signal(m):return next(w for w in cs[m][2] if w['id']=='1' and w['tick']=='178')
    assert signal(3)['agent_rgb']==signal(4)['agent_rgb'] and signal(3)['player_rgb']!=signal(4)['player_rgb']
    assert (P/'r3/watch-1-178.rlt').read_bytes()==(P/'r4/watch-1-178.rlt').read_bytes()
    assert signal(2)['agent_rgb']==signal(5)['agent_rgb'] and signal(2)['player_rgb']==signal(5)['player_rgb']
    assert signal(2)['outcome']=='failure' and signal(5)['outcome']=='pending'
    # Reversed worker input must preserve every deterministic trace and packet, excluding media.
    expected=[x.name for x in (P/'r2').iterdir() if x.suffix in ['.csv','.gz','.rlt']]
    assert expected and all(decomp(P/'r2'/f)==decomp(P/'repeat'/f) for f in expected)
    legacy=json.loads((P/'legacy-reference.json').read_text())
    assert all(sha(decomp(P/'legacy'/f))==h for f,h in legacy['files'].items());assert legacy['pair_trace']==reference
    summary={'version':'0.9','cases':case,'original_08_files_identical':len(legacy['files']),'reversed_input_files_identical':len(expected),'status':'PASS','sim_hz':60}
    (P/'qualification.json').write_text(json.dumps(summary,indent=2)+'\n')
    print('PASS:',len(case),'primary cases;',len(expected),'reversed-registration files;',len(legacy['files']),'original opt-out files; all seven isolated control bodies matched accepted native 0.8 trajectory.')
if __name__=='__main__':main()
