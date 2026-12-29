"""Actual loopback TCP qualification for optional compacted durable checkpoints.
Each principal is an independent OS process. Absolute IDs applied contiguously,
duplicate transport deliveries deliberately counted and ignored."""
import os,sys,struct,time,subprocess,multiprocessing as mp,json,hashlib,signal,socket,select
from pathlib import Path
P=Path(__file__).resolve().parent
R=P/'compaction-fixtures';R.mkdir(exist_ok=True)
def fresh(name):
 d=R/(name+'-'+str(time.time_ns()));d.mkdir();return d
def until(fn,timeout=8):
 end=time.monotonic()+timeout
 while time.monotonic()<end:
  v=fn()
  if v:return v
  time.sleep(.004)
 raise AssertionError('condition timeout')
def parse(path):
 raw=path.read_bytes();assert len(raw)>=24 and raw[:8] in (b'MRMRD02\0',b'MRMRD03\0')
 version=int(chr(raw[6]));n,h=struct.unpack_from('<QQ',raw,8);assert n==len(raw)-24
 calc=14695981039346656037
 for c in raw[24:]:calc=((calc^c)*1099511628211)&((1<<64)-1)
 assert calc==h
 rows=iter(raw[24:].decode().splitlines());tick,pressure,nb,ng,nu=map(int,next(rows).split());bodies={}
 for _ in range(nb):
  a=next(rows).split();bodies[int(a[0])]=dict(zone=int(a[1]),x=float(a[2]),v=float(a[3]),owner=int(a[5]),revision=int(a[6]))
 for _ in range(ng+nu):next(rows)
 principals=[]
 for i in range(2):
  row=list(map(int,next(rows).split()))
  if version==3:seq,ack,cursor,floor,n=row
  else:seq,ack,cursor,n=row;floor=0
  events=[]
  for j in range(n):
   a=next(rows).split();assert int(a[0])==floor+j+1
   events.append(dict(sequence=int(a[0]),entity=int(a[2]),kind=a[3],owner=int(a[8]),tick=int(a[1])))
  assert floor<=cursor<=floor+n
  principals.append(dict(seq=seq,ack=ack,cursor=cursor,floor=floor,latest=floor+n,events=events))
 assert next(rows,None) is None
 return dict(version=version,tick=tick,bodies=bodies,principals=principals,bytes=len(raw),sha256=hashlib.sha256(raw).hexdigest())
def spawn(store,metric,cap=8,compact=True,bytecap=32768,fixture=False,fault=None):
 env=os.environ.copy()
 for x in ('MRMR_DURABLE_COMPACT','MRMR_FAULT_EVENT','MRMR_FAULT_FLOOR','MRMR_ADAPTIVE_GLOBAL','MRMR_DURABLE_EVENT_CAP','MRMR_DURABLE_MAX_BYTES','MRMR_STORE'):env.pop(x,None)
 env.update(MRMR_STORE=str(store),MRMR_DURABLE_EVENT_CAP=str(cap),MRMR_DURABLE_MAX_BYTES=str(bytecap),MRMR_ADAPTIVE_GLOBAL='13')
 if compact:env['MRMR_DURABLE_COMPACT']='1'
 if fault is not None:env['MRMR_FAULT_FLOOR']=str(fault)
 server=P/('server-long' if fixture else 'server-fault' if fault is not None else 'server')
 f=metric.with_suffix('.stderr').open('w')
 p=subprocess.Popen([str(server),str(metric),'overflow'],cwd=P,env=env,stdout=subprocess.PIPE,stderr=f,text=True);f.close()
 line=p.stdout.readline();return p,int(line) if line else None
def terminate(p):
 if p is not None and p.poll() is None:p.terminate();p.wait(5)
def client(id,port,ctl):
 s=None;buf=b'';state={};events=[];acks={};errors=[];handshakes=[];duplicates=[];cursor=0;seq=0;tick=0;baseline=0;autoack=True
 def disconnect():
  nonlocal s,buf
  if s:s.close()
  s=None;buf=b''
 def send(line):
  if s:s.sendall((line+'\n').encode())
 def connect():
  nonlocal s,buf
  s=socket.create_connection(('127.0.0.1',port),2);s.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1);buf=b'';send(f'HELLO {id} local-fixture-{id} {cursor}')
 def apply(e,t,vals):
  b=dict(zone=int(vals[0]),owner=int(vals[4]),rev=int(vals[5]),tick=t)
  if e not in state or (t,b['rev'])>=(state[e]['tick'],state[e]['rev']):state[e]=b
 def message(line):
  nonlocal cursor,seq,tick,baseline
  a=line.split();tag=a[0]
  if tag=='W':tick=max(tick,int(a[2]));seq=int(a[3])
  elif tag=='C':
   floor,ack,start=map(int,a[1:]);assert floor<=start<=ack and floor<=cursor
   handshakes.append((floor,ack,start))
  elif tag=='B':baseline+=1;state.clear()
  elif tag=='T':
   tick=max(tick,int(a[1]))
   if autoack:send(f'RACK {tick} {cursor}')
  elif tag=='E':
   n,t,e,kind=int(a[1]),int(a[2]),int(a[3]),a[4]
   if n==cursor+1:cursor=n;apply(e,t,a[5:]);events.append((n,t,e,kind))
   elif n<=cursor:duplicates.append(n)
   else:errors.append(f'event_gap-{cursor}-{n}')
  elif tag=='S':apply(int(a[2]),int(a[1]),a[3:])
  elif tag=='D':state.pop(int(a[2]),None)
  elif tag=='A':acks[int(a[1])]=a[2]
  elif tag=='PONG':pass
  else:errors.append(line)
 connect()
 while True:
  readable,_,_=select.select([ctl]+([s] if s else []),[],[],.01)
  if s is not None and s in readable:
   try:
    b=s.recv(65536)
    if not b:disconnect()
    else:
     buf+=b
     while s is not None and b'\n'in buf:
      line,buf=buf.split(b'\n',1);message(line.decode())
   except (OSError,ConnectionError):disconnect()
  if ctl not in readable:continue
  q=ctl.recv();op=q[0]
  if op=='stop':disconnect();ctl.send(True);return
  if op=='snapshot':ctl.send(dict(pid=os.getpid(),tick=tick,seq=seq,cursor=cursor,states=state,events=events,acks=acks,errors=errors,handshakes=handshakes,duplicates=duplicates,baseline=baseline))
  elif op=='brief':ctl.send(dict(pid=os.getpid(),tick=tick,seq=seq,cursor=cursor,ack_count=len(acks),last_ack=acks.get(seq),errors=errors,baseline=baseline))
  elif op=='disconnect':disconnect();ctl.send(True)
  elif op=='connect':
   port=q[1];connect();ctl.send(True)
  elif op=='autoack':autoack=q[1];ctl.send(True)
  elif op=='raw':send(q[1]);ctl.send(True)
  elif op=='claims':
   ids=q[1];nums=[]
   for e in ids:
    seq+=1;nums.append(seq);acks.pop(seq,None);send(f'CMD {seq} {tick} CLAIM {e} 0 0')
   ctl.send(nums)
class Fixture:
 def __init__(self,port):
  self.workers=[]
  for i in range(2):
   p,c=mp.Pipe();w=mp.Process(target=client,args=(i,port,c));w.start();self.workers.append((p,w))
 def rpc(self,i,*q):
  p,w=self.workers[i];p.send(q);assert p.poll(4);return p.recv()
 def snap(self,i):return self.rpc(i,'snapshot')
 def brief(self,i):return self.rpc(i,'brief')
 def ready(self,baseline=1):return until(lambda:all(self.brief(i)['baseline']>=baseline and self.brief(i)['tick']>=4 for i in range(2)))
 def claim(self,ids):
  nums=self.rpc(0,'claims',ids)
  until(lambda:all(x in a for x in nums) if (a:=self.snap(0)['acks']) else False)
  assert all(self.snap(0)['acks'][x]=='OK' for x in nums)
  return nums
 def reconnect(self,port):
  for i in range(2):self.rpc(i,'disconnect');self.rpc(i,'connect',port)
 def stop(self):
  for i,(p,w) in enumerate(self.workers):
   if w.is_alive():
    try:self.rpc(i,'stop')
    except Exception:pass
   w.join(2)
   if w.is_alive():w.terminate();w.join()
def save(name,result):
 (P/(name+'-metrics.json')).write_text(json.dumps(result,indent=2));print('PASS',name,json.dumps(result))
def floors(store,n):
 def check():
  x=parse(store);return x if all(q['floor']==n and q['latest']==n and not q['events'] for q in x['principals']) else None
 return until(check)
def exact(f,n):
 for i in range(2):
  x=f.snap(i);assert x['cursor']==n and [e[0] for e in x['events']]==list(range(1,n+1))
  assert not any('event_gap' in e for e in x['errors'])
def longrun():
 d=fresh('long');store=d/'world.bin';p,port=spawn(store,d/'before.json',fixture=True);assert port
 f=Fixture(port)
 try:
  f.ready();pids=[f.brief(i)['pid']for i in range(2)];assert len(set(pids+[p.pid]))==3
  bytes0=parse(store)['bytes'];max_bytes=bytes0
  for off in range(0,320,4):
   f.claim(list(range(200+off,204+off)));q=floors(store,off+4);max_bytes=max(max_bytes,q['bytes'])
  q=floors(store,320);exact(f,320);assert all(q['bodies'][e]['owner']==0 for e in range(200,520))
  before=f.snap(0);oldpid=p.pid;p.kill();assert p.wait(5)==-signal.SIGKILL
  p,port=spawn(store,d/'after.json',fixture=True);assert port and p.pid!=oldpid
  f.reconnect(port);f.ready(2)
  # A new local transport presenting an already compacted cursor is explicitly refused.
  f.rpc(1,'disconnect');time.sleep(.03)
  with socket.create_connection(('127.0.0.1',port),1) as bad:
   bad.settimeout(2);bad.sendall(b'HELLO 1 local-fixture-1 319\n');assert bad.makefile('rb').readline()==b'ERR CURSOR_COMPACTED 320\n'
  f.rpc(1,'connect',port);until(lambda:f.brief(1)['baseline']>=3)
  # New authoritative effect after restart; no sequence renumbering.
  f.claim([10]);q=floors(store,321);exact(f,321);assert f.snap(0)['seq']==321 and q['bodies'][10]['owner']==0
  assert [f.brief(i)['pid']for i in range(2)]==pids
  f.stop();terminate(p);m=json.loads((d/'after.json').read_text())
  assert m['durable_recovered'] and all(x['durable_floor']==321 and x['durable_retained']==0 for x in m['sessions'])
  save('compaction-long',dict(actual_events_per_principal=321,retained_event_cap=8,initial_bytes=bytes0,max_acked_checkpoint_bytes=max_bytes,final_bytes=q['bytes'],old_pid=oldpid,new_pid=p.pid,client_pids=pids,compacted_stale_cursor_rejected=True,exact_contiguous_applied=True,server=m))
 finally:f.stop();terminate(p)
def offline():
 d=fresh('offline');store=d/'world.bin';p,port=spawn(store,d/'before.json');assert port;f=Fixture(port)
 try:
  f.ready();f.claim([200,201]);floors(store,2);f.rpc(1,'disconnect');time.sleep(.04)
  f.claim([202,203,204,205]);f.claim([206,207,208,209])
  q=until(lambda:(x if (x:=parse(store))['principals'][0]['floor']==10 and x['principals'][1]['latest']==10 else None))
  assert q['principals'][1]['floor']==2 and [e['sequence'] for e in q['principals'][1]['events']]==list(range(3,11))
  n=f.rpc(0,'claims',[210])[0];assert p.wait(5)==3
  a=until(lambda:(x if 'ERR DURABLE_CAPACITY' in (x:=f.snap(0))['errors'] else None));assert n not in a['acks'] and a['cursor']==10
  q=parse(store);assert q['principals'][0]['seq']==10 and q['bodies'][210]['owner']==-1 and q['principals'][1]['floor']==2
  prehash=q['sha256']
  p,port=spawn(store,d/'after.json');assert port;f.reconnect(port);f.ready(2)
  floors(store,10);exact(f,10)
  f.claim([210]);q=floors(store,11);exact(f,11);assert q['bodies'][210]['owner']==0
  save('compaction-offline',dict(offline_principal_floor_before=2,unacked_suffix=8,ninth_unacked_explicit_refusal=True,no_ack=True,old_state_unchanged=True,checkpoint_sha=prehash,all_replayed_then_retried=True,end_sequence=11))
 finally:f.stop();terminate(p)
def staged_fault():
 d=fresh('fault');store=d/'world.bin';p,port=spawn(store,d/'before.json',fault=1);assert port;f=Fixture(port)
 try:
  f.ready();f.rpc(0,'autoack',False);f.rpc(1,'autoack',False);time.sleep(.05);n=f.rpc(0,'claims',[200])[0];until(lambda:all(f.brief(i)['cursor']==1 for i in range(2)));f.rpc(0,'raw',f'RACK {f.brief(0)["tick"]} 1');assert p.wait(5)==-signal.SIGKILL
  q=parse(store);stage=Path(str(store)+'.stage');candidate=parse(stage);assert stage.exists()
  assert q['bodies'][200]['owner']==0 and q['principals'][0]['latest']==1 and q['principals'][0]['floor']==0 and len(q['principals'][0]['events'])==1
  assert candidate['principals'][0]['floor']==1 and candidate['principals'][0]['latest']==1
  # Both local clients have received the event before the server processed their ACK.
  until(lambda:all(f.brief(i)['cursor']==1 for i in range(2)))
  p,port=spawn(store,d/'after.json');assert port and not stage.exists();f.rpc(0,'autoack',True);f.rpc(1,'autoack',True);f.reconnect(port);f.ready(2)
  floors(store,1);exact(f,1)
  snaps=[f.snap(i)for i in range(2)]
  assert all(x['duplicates']==[1] and x['handshakes'][-1][2]==0 for x in snaps)
  f.claim([201]);q=floors(store,2);exact(f,2)
  save('compaction-fault',dict(crash_after_stage_fsync=True,canonical_before_prune_event_retained=True,stage_floor=1,orphan_discarded=True,each_duplicate_transport_delivery=[x['duplicates']for x in snaps],each_applied_once=True,continued_sequence=2))
 finally:f.stop();terminate(p)
def migrate():
 d=fresh('migrate');store=d/'world.bin';p,port=spawn(store,d/'legacy.json',compact=False);assert port;f=Fixture(port)
 try:
  f.ready();f.claim([200,201]);
  def acked():
   x=parse(store);return x if all(z['cursor']==2 for z in x['principals']) else None
  q=until(acked)
  assert q['version']==2 and all(z['floor']==0 and len(z['events'])==2 for z in q['principals'])
  f.rpc(0,'disconnect');f.rpc(1,'disconnect');terminate(p)
  p,port=spawn(store,d/'migrated.json');assert port
  q3=parse(store);assert q3['version']==3 and all(z['floor']==0 and len(z['events'])==2 for z in q3['principals'])
  assert q3['bodies']==q['bodies']
  f.reconnect(port);f.ready(2);q4=floors(store,2);exact(f,2)
  f.stop();terminate(p);raw=store.read_bytes()
  p,port=spawn(store,d/'downgrade.json',compact=False);assert port is None and p.wait(5)==4 and store.read_bytes()==raw
  for name,bad in [('corrupt',raw[:-1]+bytes([raw[-1]^1])),('truncated',raw[:-3])]:
   badpath=d/(name+'.bin');badpath.write_bytes(bad);z,pt=spawn(badpath,d/(name+'.json'));assert pt is None and z.wait(5)==4 and badpath.read_bytes()==bad
  save('compaction-migration',dict(d02_to_d03_atomic=True,legacy_acks_not_pruned_until_fresh_ack=True,world_preserved=True,retained_after_fresh_ack=0,downgrade_rejected_unchanged=True,corrupt_d03_refused_before_listen=True,truncated_d03_refused_before_listen=True))
 finally:f.stop();terminate(p)
def bad_ack():
 d=fresh('badack');store=d/'world.bin';p,port=spawn(store,d/'before.json');assert port;f=Fixture(port)
 try:
  f.ready();f.rpc(1,'autoack',False);time.sleep(.03);last=parse(store)['principals'][1]['ack'];until(lambda:f.brief(1)['tick']>=last+3)
  f.claim([200]);until(lambda:f.brief(1)['cursor']==1)
  q=until(lambda:(x if (x:=parse(store))['principals'][0]['floor']==1 else None));t=q['principals'][1]['events'][0]['tick']
  assert t>last
  f.rpc(1,'raw',f'RACK {t-1} 1');until(lambda:'ERR ACK_CURSOR'in f.snap(1)['errors'])
  f.rpc(1,'raw',f'RACK {f.brief(1)["tick"]} 2');until(lambda:f.snap(1)['errors'].count('ERR ACK_CURSOR')==2)
  q=parse(store);assert q['principals'][1]['floor']==0 and q['principals'][1]['cursor']==0 and len(q['principals'][1]['events'])==1
  f.rpc(1,'autoack',True);floors(store,1);exact(f,1)
  save('compaction-ack',dict(ack_before_event_tick_rejected=True,ack_ahead_of_offered_event_rejected=True,unacknowledged_record_preserved=True,subsequent_valid_ack_compacts=True))
 finally:f.stop();terminate(p)
def older_than_hot():
 d=fresh('hot');store=d/'world.bin';p,port=spawn(store,d/'before.json',cap=80);assert port;f=Fixture(port)
 try:
  f.ready();f.claim([200,201]);floors(store,2);f.rpc(1,'disconnect');time.sleep(.04)
  for off in range(2,70,4):
   f.claim(list(range(200+off, min(270,204+off))))
  q=until(lambda:(x if (x:=parse(store))['principals'][0]['floor']==70 and x['principals'][1]['latest']==70 else None))
  assert q['principals'][1]['floor']==2 and [e['sequence'] for e in q['principals'][1]['events']]==list(range(3,71))
  p.kill();assert p.wait(5)==-signal.SIGKILL
  p,port=spawn(store,d/'after.json',cap=80);assert port;f.reconnect(port);f.ready(2)
  floors(store,70);exact(f,70)
  f.claim([10]);floors(store,71);exact(f,71)
  assert not any(f.snap(i)['duplicates'] for i in range(2))
  f.stop();terminate(p);m=json.loads((d/'after.json').read_text())
  assert m['durable_older_than_hot_replays']==4 and m['durable_recovered']
  save('compaction-hot',dict(nonzero_floor=2,unacknowledged_suffix=68,older_than_hot_replayed=4,final_applied_contiguous=71,server_restarted=True,no_duplicate_effects=True))
 finally:f.stop();terminate(p)
if __name__=='__main__':
 for name in (sys.argv[1:] or ['longrun','offline','staged_fault','migrate','bad_ack','older_than_hot']):globals()[name]()
