"""Actual RC2 two-client processes; restart, older-than-hot replay, corruption and cap rejection."""
import os,sys,struct,time,subprocess,multiprocessing as mp,json,hashlib,signal
from pathlib import Path
from test_session import client
P=Path(__file__).resolve().parent
R=P/'durable-fixtures'
R.mkdir(exist_ok=True)
SERVER=os.environ.get('MRMR_SERVER',str(P/'server'))
def parse(path):
 raw=path.read_bytes();assert len(raw)>=24 and raw[:8]==b'MRMRD02\0'
 n,h=struct.unpack_from('<QQ',raw,8);assert n==len(raw)-24
 calc=14695981039346656037
 for c in raw[24:]:calc=((calc^c)*1099511628211)&((1<<64)-1)
 assert calc==h
 rows=iter(raw[24:].decode().splitlines())
 tick,pressure,nb,ng,nu=map(int,next(rows).split())
 bodies={}
 for _ in range(nb):
  a=next(rows).split();bodies[int(a[0])]=dict(zone=int(a[1]),x=float(a[2]),v=float(a[3]),owner=int(a[5]),revision=int(a[6]))
 gates=[next(rows)for _ in range(ng)]
 users=[next(rows)for _ in range(nu)]
 principals=[]
 for i in range(2):
  seq,ack,cursor,n=map(int,next(rows).split());events=[]
  for j in range(n):
   a=next(rows).split();assert int(a[0])==j+1;events.append(dict(sequence=int(a[0]),entity=int(a[2]),kind=a[3],owner=int(a[8]),tick=int(a[1])))
  principals.append(dict(seq=seq,ack=ack,cursor=cursor,events=events))
 assert next(rows,None) is None
 return dict(tick=tick,pressure=pressure,bodies=bodies,principals=principals,bytes=len(raw),sha256=hashlib.sha256(raw).hexdigest())
def spawn(store,metric,cap=None,bytecap=None,fault=None):
 env=os.environ.copy();env['MRMR_STORE']=str(store)
 if cap is not None:env['MRMR_DURABLE_EVENT_CAP']=str(cap)
 if bytecap is not None:env['MRMR_DURABLE_MAX_BYTES']=str(bytecap)
 if fault is not None:env['MRMR_FAULT_EVENT']=str(fault)
 log=metric.with_suffix('.stderr')
 f=log.open('w');p=subprocess.Popen([str(P/'server-fault') if fault is not None else SERVER,str(metric),'overflow'],cwd=P,env=env,stdout=subprocess.PIPE,stderr=f,text=True)
 line=p.stdout.readline();f.close()
 if not line:return p,None
 return p,int(line)
class Fixture:
 def __init__(self,port):
  self.workers=[]
  for i in range(2):
   p,c=mp.Pipe();w=mp.Process(target=client,args=(i,port,c));w.start();self.workers.append((p,w))
 def rpc(self,i,*q):
  p=self.workers[i][0];p.send(q);assert p.poll(3);return p.recv()
 def snap(self,i):return self.rpc(i,'snapshot')
 def stop(self):
  for i,(p,w) in enumerate(self.workers):
   try:self.rpc(i,'stop')
   except Exception:pass
   w.join(2)
   if w.is_alive():w.terminate();w.join()
 def claim(self,i,entity):
  n=self.rpc(i,'cmd','CLAIM',entity,0,0,None,None)
  assert until(lambda:self.snap(i)['acks'].get(n))=='OK'
  return n
def until(fn,timeout=6):
 end=time.monotonic()+timeout
 while time.monotonic()<end:
  v=fn()
  if v:return v
  time.sleep(.01)
 raise AssertionError('condition timeout')
def terminate(p):
 if p.poll() is None:p.terminate();p.wait(5)
def fresh(name):
 # Unique directory permits repeated runs without deleting checkpoints.
 d=R/(name+'-'+str(time.time_ns()));d.mkdir();return d
def normal():
 d=fresh('restart');store=d/'session.bin';p,port=spawn(store,d/'before.json');assert port
 f=Fixture(port)
 try:
  until(lambda:all(f.snap(i)['tick']>=4 for i in range(2)))
  ids=[f.snap(i)['pid']for i in range(2)];assert len(set(ids+[p.pid]))==3
  locked,otherport=spawn(store,d/'lock.json');assert otherport is None and locked.wait(5)==4 and 'store lock' in (d/'lock.stderr').read_text()
  assert f.snap(1)['cursor']==0;f.rpc(1,'disconnect');time.sleep(.04)
  for entity in range(200,270):f.claim(0,entity)
  until(lambda:f.snap(0)['cursor']==70)
  snap=until(lambda:(q if (q:=parse(store))['principals'][0]['cursor']==70 else None))
  assert len(snap['principals'][0]['events'])==len(snap['principals'][1]['events'])==70
  assert all(snap['bodies'][i]['owner']==0 for i in range(200,270));assert snap['principals'][0]['seq']==70
  pre=f.snap(0);oldpid=p.pid
  # No orderly shutdown: kill actual host while both clients keep their local state/cursors.
  p.kill();assert p.wait(timeout=4)==-signal.SIGKILL
  f.rpc(0,'disconnect')
  checkpoint=parse(store);assert checkpoint['tick']>=snap['tick'];assert checkpoint['principals'][0]['cursor']==70
  p,port=spawn(store,d/'after.json');assert port and p.pid!=oldpid
  f.rpc(0,'connect',port);f.rpc(1,'connect',port)
  until(lambda:f.snap(1)['cursor']==70 and f.snap(1)['baseline']>=2)
  until(lambda:f.snap(0)['baseline']>=2)
  a,b=f.snap(0),f.snap(1)
  assert [a['pid'],b['pid']]==ids and a['cursor']==b['cursor']==70 and b['reset']==0
  assert len(b['events'])==70 and [e[0] for e in b['events']]==list(range(1,71))
  assert len(a['events'])==70 and all(a['states'][i]['owner']==b['states'][i]['owner']==0 for i in range(200,270))
  # Continue authoritative mutation after recovery. Acknowledged input seq restored, no reused sequence.
  assert a['seq']==70
  f.claim(0,10);until(lambda:all(f.snap(i)['cursor']==71 for i in range(2)))
  after=until(lambda:(q if (q:=parse(store))['principals'][1]['cursor']==71 and q['principals'][0]['cursor']==71 else None))
  assert len(after['principals'][0]['events'])==len(after['principals'][1]['events'])==71 and after['bodies'][10]['owner']==0
  # Stale pre-crash input id remains rejected after restart.
  n=f.rpc(0,'cmd','CLAIM',11,0,0,70,None);assert until(lambda:f.snap(0)['acks'].get(n))=='STALE_SEQ'
  result=dict(old_server_pid=oldpid,new_server_pid=p.pid,client_pids=ids,crash_signal='SIGKILL',precrash_cursor=pre['cursor'],precrash_tick=checkpoint['tick'],restart_tick=after['tick'],precrash_bytes=checkpoint['bytes'],latest_bytes=after['bytes'],precrash_store_sha=checkpoint['sha256'],postresume_store_sha=after['sha256'],older_than_hot_replay=6,replayed_events_exact=70,expired_effects=0,reset_baseline_count=b['reset'],continued_event=71,concurrent_writer_lock_rejected=True,latest_ack_cursors=[x['cursor']for x in after['principals']],input_sequence_retained=True,stale_input_after_restart_rejected=True)
  f.stop();terminate(p)
  m=json.loads((d/'after.json').read_text());assert m['durable_recovered'] and m['durable_older_than_hot_replays']==6 and m['sessions'][1]['reset_baselines']==0
  result['postrestart_server_metrics']=m
  # Both corruption modes are independently immutable copies; rejection occurs before network bind.
  raw=store.read_bytes();corrupt=bytearray(raw);corrupt[-5]^=1
  for name,data in [('corrupt',bytes(corrupt)),('truncated',raw[:-9])]:
   q=d/(name+'.bin');q.write_bytes(data);bad,pt=spawn(q,d/(name+'.json'));assert pt is None and bad.wait(5)==4 and q.read_bytes()==data
   assert 'DURABLE_START_REJECT' in (d/(name+'.stderr')).read_text();result[name+'_rejected_before_listen_unchanged']=True
  (P/'restart-metrics.json').write_text(json.dumps(result,indent=2));print('PASS restart',result)
  return result
 finally:
  if any(w.is_alive() for p0,w in f.workers):f.stop()
  terminate(p)
def capacity():
 d=fresh('capacity');store=d/'session.bin';p,port=spawn(store,d/'before.json',cap=8);assert port
 f=Fixture(port)
 try:
  until(lambda:all(f.snap(i)['tick']>=4 for i in range(2)))
  for entity in range(200,208):f.claim(0,entity)
  until(lambda:all(f.snap(i)['cursor']==8 for i in range(2)))
  durable=until(lambda:(q if (q:=parse(store))['principals'][0]['cursor']==8 and q['principals'][1]['cursor']==8 else None))
  n=f.rpc(0,'cmd','CLAIM',208,0,0,None,None)
  assert p.wait(timeout=5)==3
  a=until(lambda:(x if 'ERR DURABLE_CAPACITY' in (x:=f.snap(0))['errors'] else None))
  assert n not in a['acks'] and a['cursor']==8
  q=parse(store);assert all(len(x['events'])==8 for x in q['principals']) and q['principals'][0]['seq']==8 and q['bodies'][208]['owner']==-1
  metrics=json.loads((d/'before.json').read_text());assert metrics['durable_blocked'] and metrics['durable_committed_tick']==q['tick'] and all(x['latest_event']==8 for x in metrics['sessions'])
  # Recovery under same cap, no silent truncation or invented ninth owner.
  p,port=spawn(store,d/'after.json',cap=8);assert port
  for i in range(2):f.rpc(i,'disconnect');f.rpc(i,'connect',port)
  until(lambda:all(f.snap(i)['baseline']>=2 for i in range(2)))
  assert all(f.snap(i)['cursor']==8 and f.snap(i)['states'][208]['owner']==-1 for i in range(2))
  result=dict(cap_events_per_principal=8,accepted_events=8,rejected_ninth_explicit=True,no_ack_for_rejected=True,durable_input_sequence=8,rejected_owner_unmodified=True,prior_bytes=q['bytes'],prior_state_sha=q['sha256'],server_returncode=3,restart_exact=True,server_metrics=metrics)
  (P/'capacity-metrics.json').write_text(json.dumps(result,indent=2));print('PASS capacity',result)
 finally:f.stop();terminate(p)
def byte_capacity():
 d=fresh('bytecap');store=d/'session.bin';p,port=spawn(store,d/'before.json',bytecap=4096);assert port
 f=Fixture(port)
 try:
  until(lambda:all(f.snap(i)['tick']>=4 for i in range(2)));commits=0
  for entity in range(200,270):
   n=f.rpc(0,'cmd','CLAIM',entity,0,0,None,None)
   def status():
    x=f.snap(0)
    return x['acks'].get(n) or ('STOP' if 'ERR DURABLE_CAPACITY' in x['errors'] else None)
   a=until(status)
   if a=='STOP':break
   assert a=='OK';commits+=1
  assert 0<commits<70 and p.wait(5)==3
  q=parse(store);assert q['bytes']<=4096 and all(len(x['events'])==commits for x in q['principals']) and q['bodies'][200+commits]['owner']==-1
  assert f.snap(0)['acks'].get(n) is None
  m=json.loads((d/'before.json').read_text());assert all(x['latest_event']==commits for x in m['sessions'])
  out=dict(byte_cap=4096,durable_bytes=q['bytes'],accepted_events=commits,rejected_next_without_ack=True,rejected_owner_unchanged=True,process_exit=3,metrics=m)
  (P/'byte-capacity-metrics.json').write_text(json.dumps(out,indent=2));print('PASS byte capacity',out)
 finally:f.stop();terminate(p)
def prepublication_crash():
 d=fresh('fault');store=d/'session.bin';p,port=spawn(store,d/'before.json',fault=2);assert port
 f=Fixture(port)
 try:
  until(lambda:all(f.snap(i)['tick']>=4 for i in range(2)));f.claim(0,200);until(lambda:all(f.snap(i)['cursor']==1 for i in range(2)))
  n=f.rpc(0,'cmd','CLAIM',201,0,0,None,None)
  assert p.wait(5)==-signal.SIGKILL
  a=f.snap(0);b=f.snap(1);assert n not in a['acks'] and a['cursor']==b['cursor']==1
  q=parse(store);assert q['bodies'][201]['owner']==-1 and len(q['principals'][0]['events'])==1 and q['principals'][0]['seq']==1
  stage=Path(str(store)+'.stage');assert stage.exists()
  candidate=parse(stage);assert len(candidate['principals'][0]['events'])==2 and candidate['bodies'][201]['owner']==0
  ambig=d/'ambiguous.bin';orphan=Path(str(ambig)+'.stage');orphan.write_bytes(stage.read_bytes())
  bad,pt=spawn(ambig,d/'ambiguous.json');assert pt is None and bad.wait(5)==4 and orphan.exists() and not ambig.exists()
  p,port=spawn(store,d/'after.json');assert port and not stage.exists()
  for i in range(2):f.rpc(i,'disconnect');f.rpc(i,'connect',port)
  until(lambda:all(f.snap(i)['baseline']>=2 for i in range(2)));assert f.snap(0)['seq']==1
  assert f.snap(1)['states'][201]['owner']==-1
  f.claim(0,201);until(lambda:all(f.snap(i)['cursor']==2 for i in range(2)))
  a,b=f.snap(0),f.snap(1);assert [e[2] for e in a['events']]==[200,201] and [e[2] for e in b['events']]==[200,201]
  assert all(x['states'][201]['owner']==0 for x in (a,b))
  out=dict(crash_window='after temporary checkpoint fsync, before atomic rename',staged_event_unpublished=True,old_checkpoint_recovered=True,retry_same_sequence_accepted=True,each_client_exact_events=[200,201],committed_before=1,committed_after_retry=2,orphans_not_promoted=True,ambiguous_first_start_orphan_rejected=True,fixed_stage_cleaned_after_valid_recovery=True)
  (P/'prepublication-crash-metrics.json').write_text(json.dumps(out,indent=2));print('PASS prepublication crash',out)
 finally:f.stop();terminate(p)
if __name__=='__main__':normal();capacity();byte_capacity();prepublication_crash()
