from pathlib import Path
import re,json,sys,statistics
P=Path(__file__).parent;S=Path('/tmp/foliage-v7-optics-0956')
keys=['resident','active','inside','culled','nativeSubmitted','fieldHash','fieldBytes','fieldW','fieldH','fieldD','fieldTiles','opticalLeaves','opticalWood','opticalOverflow','opticalSaturation','depositedQ','storedQ','shadowQueries','shadowAttenuated','frameHash']
def rows(p):
 return [(l.split()[0],dict(re.findall(r'(\w+)=([^\s]+)',l))) for l in open(p) if 'luminar=' in l]
def compare(a,b):
 a,b=rows(a),rows(b);assert len(a)==len(b)
 for (x,u),(y,v) in zip(a,b):
  assert x==y
  for k in keys:assert u[k]==v[k],(x,k,u[k],v[k])
 return {'all_rows_exact':len(a),'moving_rows_exact':sum(x=='wind-camera'for x,u in a),'keys':keys}
out={}
for mode in ['benchmark-incremental','v2-benchmark','v3-benchmark','paired-incremental3','paired-optics']:
 p=P/mode
 if (p/'native.log').exists():
  reference=P/('paired-optics' if mode.startswith('paired-') else 'benchmark-optics')
  out[mode]=compare(reference/'native.log',p/'native.log')
  assert (reference/'raw.sha256').read_bytes()==(p/'raw.sha256').read_bytes()
for mode in ['growth','v2-growth','v3-growth']:
 p=P/mode
 if (p/'native.log').exists():
  out[mode]=compare(S/'optics/native.log',p/'native.log')
  assert (S/'optics/raw.sha256').read_bytes()==(p/'raw.sha256').read_bytes()
json.dump(out,open(P/'all-parity.json','w'),indent=2)
perf={}
for mode in ['benchmark-optics','benchmark-incremental','v2-benchmark','v3-benchmark','paired-incremental3','paired-optics']:
 p=P/mode
 if not (p/'native.log').exists():continue
 r=rows(p/'native.log');wind=[u for x,u in r if x=='wind-camera'];assert len(wind)==30
 o={}
 for k in ['fieldMs','ms','quantMs','prefixMs','hashMs','cacheBytes','touchedColumns','rawUpdates','unchangedSplats','changedSplats','tileAllocated','tileFreed','fieldResets']:
  vals=[float(u[k]) for u in wind];o[k]={'median':statistics.median(vals),'min':min(vals),'max':max(vals),'sum':sum(vals)}
 line=next(l for l in open(p/'native.log')if l.startswith('actualMotionFrames='));o['motion']=dict(re.findall(r'(\w+)=([^\s]+)',line));o['process']=json.load(open(p/'native.measure.json'));perf[mode]=o
json.dump(perf,open(P/'performance.json','w'),indent=2)
print([(k,v['moving_rows_exact'],v['all_rows_exact'])for k,v in out.items()])
