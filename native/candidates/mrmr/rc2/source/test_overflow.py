"""Separate real two-client protocol test of journal expiry and explicit state rebase."""
import os,subprocess,time,multiprocessing as mp,json
from pathlib import Path
from test_session import client
ROOT=Path(__file__).resolve().parent
server=subprocess.Popen([os.environ.get('MRMR_SERVER',str(ROOT/'server')),str(ROOT/'overflow-server-metrics.json'),'overflow'],cwd=ROOT,stdout=subprocess.PIPE,text=True)
port=int(server.stdout.readline());workers=[]
def rpc(i,*q):
 p=workers[i][0];p.send(q);assert p.poll(2);return p.recv()
def snap(i):return rpc(i,'snapshot')
def until(fn,timeout=4):
 end=time.monotonic()+timeout
 while time.monotonic()<end:
  v=fn()
  if v:return v
  time.sleep(.008)
 raise AssertionError('condition timeout')
try:
 for i in range(2):
  p,c=mp.Pipe();w=mp.Process(target=client,args=(i,port,c));w.start();workers.append((p,w))
 until(lambda:all(snap(i)['tick']>=4 for i in range(2)))
 assert snap(1)['cursor']==0;rpc(1,'disconnect');time.sleep(.07)
 for entity in range(200,270):
  n=rpc(0,'cmd','CLAIM',entity,0,0,None,None)
  assert until(lambda:snap(0)['acks'].get(n))=='OK'
 until(lambda:snap(0)['cursor']==70)
 rpc(1,'connect');until(lambda:snap(1)['cursor']==70 and snap(1)['reset']==1 and snap(1)['baseline']>=2)
 a,b=snap(0),snap(1)
 assert not a['errors'] and not b['errors']
 assert all(a['states'][i]['owner']==b['states'][i]['owner']==0 for i in range(200,270))
 assert len(b['events'])==64 and b['events'][0][0]==7 and b['events'][-1][0]==70
 # Expired six events not falsely reported as delivered. Baseline state is correct, but this is not zero historical-effect loss.
 result=dict(committed_claims=70,live_receiver_events=len(a['events']),resumed_events=len(b['events']),expired_history=6,explicit_reset=True,restored_canonical_owners=70,replayed_range=[7,70],no_event_gap_after_reset=True,history_retention_gate='HOLD durable replay missing; baseline state recovered, expired effects not replayed',server_pid=server.pid,client_pids=[a['pid'],b['pid']])
 (ROOT/'overflow-client-metrics.json').write_text(json.dumps(result,indent=2));print(result)
finally:
 for i,(p,w) in enumerate(workers):
  try:rpc(i,'stop')
  except Exception:pass
  w.join(2)
  if w.is_alive():w.terminate();w.join()
 server.terminate();server.wait(timeout=3)
