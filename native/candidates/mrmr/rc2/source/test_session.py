"""Two independent client processes + live loopback server (no in-process transport shortcuts)."""
import os, time, socket, select, subprocess, multiprocessing as mp, json, statistics, sys
from pathlib import Path
ROOT=Path(__file__).resolve().parent
def client(id,port,ctl):
 s=None;buf=b'';state={};events=[];deletes=[];acks={};pings={};rtts=[];cursor=0;seq=0;tick=0;messages=0;received=0;sent=0;welcome=0;baseline=0;reset=0;pause_until=0;errors=[]
 def send(text):
  nonlocal sent
  b=(text+'\n').encode();s.sendall(b);sent+=len(b)
 def connect():
  nonlocal s,buf
  s=socket.create_connection(('127.0.0.1',port),2);s.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1);buf=b'';send(f'HELLO {id} local-fixture-{id} {cursor}')
 def apply(e,t,vals):
  b=dict(zone=int(vals[0]),x=float(vals[1]),v=float(vals[2]),channel=int(vals[3]),owner=int(vals[4]),rev=int(vals[5]),value=float(vals[6]),tick=t)
  if e not in state or (t,b['rev'])>=(state[e]['tick'],state[e]['rev']):state[e]=b
 def message(line):
  nonlocal cursor,seq,tick,welcome,baseline,reset,messages
  a=line.split();tag=a[0];messages+=1
  if tag=='W':
   welcome+=1;tick=max(tick,int(a[2]));seq=int(a[3])
  elif tag=='RESET':
   reset+=1;cursor=int(a[1]);state.clear()
  elif tag=='B':
   baseline+=1;state.clear()
  elif tag=='T':
   tick=max(tick,int(a[1]));send(f'RACK {tick} {cursor}')
  elif tag=='E':
   n,t,e,kind=int(a[1]),int(a[2]),int(a[3]),a[4]
   if n==cursor+1:
    cursor=n;apply(e,t,a[5:]);events.append((n,t,e,kind,int(a[5]),int(a[9])))
   elif n>cursor+1:errors.append(f'event_gap-{cursor}-{n}')
  elif tag=='S': apply(int(a[2]),int(a[1]),a[3:])
  elif tag=='D':
   d=int(a[2]);state.pop(d,None);deletes.append(d)
  elif tag=='A':acks[int(a[1])]=a[2]
  elif tag=='PONG':
   n=int(a[1]);rtts.append((time.perf_counter()-pings.pop(n))*1000)
  else:errors.append(line)
 connect()
 while True:
  eligible=s is not None and time.monotonic()>=pause_until
  readable,_,_=select.select([ctl]+([s] if eligible else []),[],[],.01)
  if s is not None and s in readable:
   try:b=s.recv(65536)
   except OSError:b=b""
   if not b:s.close();s=None
   else:
    received+=len(b);buf+=b
    while b'\n'in buf:
     line,buf=buf.split(b'\n',1);message(line.decode())
  if ctl in readable:
   q=ctl.recv();op=q[0]
   if op=='stop':
    if s:s.close()
    ctl.send(True);return
   elif op=='snapshot':ctl.send(dict(pid=os.getpid(),tick=tick,seq=seq,cursor=cursor,states=state,events=events,deletes=deletes,acks=acks,rtts=rtts,received=received,sent=sent,welcome=welcome,baseline=baseline,reset=reset,errors=errors,messages=messages))
   elif op=='disconnect':
    if s:s.close();s=None
    ctl.send(True)
   elif op=='connect':
    if len(q)>1:port=q[1]
    connect();ctl.send(True)
   elif op=='pause':pause_until=time.monotonic()+q[1];ctl.send(True)
   elif op=='cmd':
    _,act,entity,zone,value,override_seq,override_tick=q
    n=seq+1 if override_seq is None else override_seq
    if override_seq is None:seq=n
    base=tick if override_tick is None else override_tick
    if n in acks:del acks[n]
    send(f'CMD {n} {base} {act} {entity} {zone} {value}')
    ctl.send(n)
   elif op=='ping':
    n=q[1];pings[n]=time.perf_counter();send(f'PING {n}');ctl.send(True)

def main():
 server=subprocess.Popen([os.environ.get('MRMR_SERVER',str(ROOT/'server')),str(ROOT/'server-metrics.json')],cwd=ROOT,stdout=subprocess.PIPE,text=True)
 portline=server.stdout.readline();assert portline;port=int(portline)
 workers=[]
 def rpc(i,*q):
  p=workers[i][0];p.send(q);assert p.poll(2),f'client{i} RPC timeout';return p.recv()
 def snap(i):return rpc(i,'snapshot')
 def until(fn,timeout=3):
  end=time.monotonic()+timeout
  while time.monotonic()<end:
   x=fn()
   if x:return x
   time.sleep(.015)
  raise AssertionError('condition timeout')
 def cmd(i,act,entity,zone,value,expect='OK',ss=None,tt=None):
  n=rpc(i,'cmd',act,entity,zone,value,ss,tt)
  result=until(lambda:snap(i)['acks'].get(n));assert result==expect,(i,act,n,result,expect)
  return n
 def both_owner(entity):
  a,b=snap(0),snap(1)
  return a['states'].get(entity,{}).get('owner',-1)>=0 and a['states'][entity]['owner']==b['states'].get(entity,{}).get('owner')
 tests={}
 try:
  for i in range(2):
   p,c=mp.Pipe();proc=mp.Process(target=client,args=(i,port,c));proc.start();workers.append((p,proc))
  until(lambda: all(snap(i)['tick']>=4 for i in range(2)))
  initial=[snap(i) for i in range(2)]
  assert all(20 in x['states']and 21 not in x['states'] for x in initial)
  assert initial[0]['pid']!=initial[1]['pid'] and all(x['pid']!=server.pid for x in initial)
  tests['independent_processes']=[server.pid,initial[0]['pid'],initial[1]['pid']]
  # A separate actual unauthorized socket cannot join, ping, or steal a live principal.
  with socket.create_connection(('127.0.0.1',port),1) as bad:
   bad.settimeout(1)
   with bad.makefile('rwb',buffering=0) as io:
    for message,expected in [(b'HELLO 0 wrong 0\n',b'ERR HELLO\n'),(b'HELLO 0 local-fixture-0 0\n',b'ERR ACTIVE\n'),(b'PING 1\n',b'ERR AUTH\n')]:
     io.write(message);assert io.readline()==expected
  tests['wrong_token_duplicate_principal_unauthenticated_rejected']=True
  # Concurrent authority requests. The server may receive one first; exactly one owner commits.
  a=rpc(0,'cmd','CLAIM',10,0,0,None,None);b=rpc(1,'cmd','CLAIM',10,0,0,None,None)
  until(lambda:both_owner(10));A=until(lambda:snap(0)['acks'].get(a));B=until(lambda:snap(1)['acks'].get(b));assert (A=='OK')+(B=='OK')==1
  owner=snap(0)['states'][10]['owner'];tests['symmetric_claim_owner']=owner
  until(lambda:all(any(e[2]==10 and e[3]=='claim' for e in snap(i)['events']) for i in range(2)))
  cmd(0,'CLAIM',11,0,0,'STALE_SEQ',ss=snap(0)['seq'])
  until(lambda:snap(0)['tick']>15)
  old=snap(0)['seq']+1;cmd(0,'CLAIM',11,0,0,'INVALID',ss=old,tt=0)
  cmd(0,'CLAIM',11,0,0,'INVALID',ss=old,tt=snap(0)['tick']+100)
  cmd(0,'CLAIM',11,0,0,'SEQ_GAP',ss=old+1)
  tests['stale_and_future_input_rejected']=True
  # Disconnect while logical membership remains; commit follows the authenticated stream.
  offline=snap(1);rpc(1,'disconnect');time.sleep(.12);cmd(0,'CLAIM',11,0,0)
  assert snap(0)['states'][11]['owner']==0
  rpc(1,'connect');until(lambda:snap(1)['welcome']==2 and snap(1)['cursor']>offline['cursor'])
  until(lambda:both_owner(11));after=snap(1)
  assert sum(e[2]==11 and e[3]=='claim' for e in after['events'])==1
  tests['reconnect_replayed_exactly_once']=True
  # Move B's observer through an open matter gate. Non-matter channels remain partitioned.
  cmd(0,'CLAIM',30,0,0)
  cmd(1,'MOVE',0,0,4);cmd(1,'MOVE',0,1,4)
  until(lambda:21 in snap(1)['states'] and 20 not in snap(1)['states'])
  assert 20 in snap(0)['states'] and 21 not in snap(0)['states']
  assert 23 in snap(1)['states'] and 22 not in snap(1)['states'] and 20 in snap(1)['deletes']
  tests['enclosure_transfer_and_channel_removal']=True
  # B cannot drive A-owned body; authenticated but ownership validation rejects.
  cmd(1,'DRIVE',30,1,1,'REJECT')
  tests['authority_ownership_validation']=True
  rpc(1,'pause',.24);cmd(0,'DRIVE',30,0,1)
  until(lambda:all(any(e[2]==30 and e[3]=='cross' for e in snap(i)['events']) for i in range(2)))
  until(lambda:all(snap(i)['states'][30]['zone']==1 for i in range(2)))
  vals=[snap(i)['states'][30] for i in range(2)];assert vals[0]['rev']==vals[1]['rev'] and vals[0]['owner']==vals[1]['owner']==0
  tests['asymmetric_receiver_pause_cross_commit_convergence']=True
  # Real request/response latency on sockets, no harness timing substituted.
  for n in range(25):
   for i in range(2):rpc(i,'ping',n)
   until(lambda:all(len(snap(i)['rtts'])>=n+1 for i in range(2)))
  steady_start=time.monotonic();initial_tick=min(snap(i)['tick'] for i in range(2));until(lambda:min(snap(i)['tick'] for i in range(2))>=initial_tick+180,5);steady_elapsed=time.monotonic()-steady_start
  final=[snap(i) for i in range(2)]
  assert all(not x['errors'] for x in final)
  metrics=[]
  for i,x in enumerate(final):
   r=sorted(x['rtts']);metrics.append(dict(id=i,tick=x['tick'],bytes_in=x['received'],bytes_out=x['sent'],cursor=x['cursor'],messages=x['messages'],pings=len(r),ping_rtt_ms_p50=statistics.median(r),ping_rtt_ms_p95=r[int(.95*(len(r)-1))],ping_rtt_ms_max=max(r),baseline=x['baseline'],event_count=len(x['events']),events=x['events'],interest_removals=len(x['deletes'])))
  result=dict(transport='IPv4 TCP 127.0.0.1; separate server and two client OS processes; no WAN or PS4',validation=tests,clients=metrics,pass_all=True,sustained_ticks=180,sustained_elapsed_s=steady_elapsed)
  (ROOT/'client-metrics.json').write_text(json.dumps(result,indent=2))
  print(json.dumps(result,indent=2))
 finally:
  for i,(p,w) in enumerate(workers):
   try:rpc(i,'stop')
   except Exception:pass
   w.join(2)
   if w.is_alive():w.terminate();w.join()
  server.terminate();server.wait(timeout=3)
if __name__=='__main__':main()
