from pathlib import Path
import json,statistics, re
P=Path(__file__).parent
keys='resident active inside culled low mid high lowDepthWrites woodPaths woodCulled woodRibbon woodTri leafTri compoundLeaves compoundLeaflets compoundLamina compoundStem compoundAttachM nativeSubmitted batches depthPixels texmatSamples leafColourSamples transmittedSamples frameHash evaluated coarseRejected groupsTested groupsRejected groupBytes shadowQueries shadowAttenuated fieldHash fieldBuilds fieldBytes fieldW fieldH fieldD fieldQ fieldDZ fieldTiles fieldTotalTiles opticalLeaves opticalWood opticalOverflow opticalSaturation depositedQ storedQ changedSplats unchangedSplats rawUpdates touchedColumns tileAllocated tileFreed rawSaturatedCells depositionSaturation prefixSaturation'.split()
def rows(path):return [(l.split()[0],dict(x.split('=',1)for x in l.split()[1:]))for l in path.read_text().splitlines() if ' frameHash='in l]
def exact(a,b):
 aa,bb=rows(a),rows(b);assert len(aa)==len(bb)
 for (n,x),(m,y)in zip(aa,bb):
  assert n==m
  for k in keys:assert x[k]==y[k],(n,k,x[k],y[k])
 return len(aa)
def stats(path):
 s=path.read_text();r=[x for n,x in rows(path)if n=='wind-camera'];assert len(r)==30
 pattern=re.search(r'actualMotionFrames=30.*?seconds=([\d.]+) fps=([\d.]+)',s)
 out={'seconds':float(pattern[1]),'fps':float(pattern[2]),'peak_rss_bytes':int(re.search(r'peakRSSKiB=(\d+)',s)[1])*1024,'max_cache':max(int(x['cacheBytes'])for x in r),'median_ms':{k:statistics.median(float(x[k])for x in r)for k in 'ms woodMs leafMs rasterMs groundMs fieldMs quantMs prefixMs hashMs'.split()}}
 for k in ['poseUsed','ribbonHit','ribbonMiss']:
  if k in r[0]:out[k+'_sum']=sum(int(x[k])for x in r)
 assert out['peak_rss_bytes']<256000000
 return out

old=Path('/tmp/foliage-v6/0')
base=P/'A5';assert exact(old/'clean5-visibility5.log',base/'native.log')==43
assert (old/'clean5-visibility5.raw.sha256').read_bytes()==(base/'raw.sha256').read_bytes()
out={'exact_prior_report_rows':43,'exact_prior_keys':len(keys),'exact_raw_RGB':9,'runs':{}}
runs=['A5','B7','C7','D5'] if (P/'D5/raw.sha256').exists() else ['A5','B7']
for name in runs:
 p=P/name;assert exact(base/'native.log',p/'native.log')==43
 assert (base/'raw.sha256').read_bytes()==(p/'raw.sha256').read_bytes()
 a=stats(p/'native.log');r=[x for n,x in rows(p/'native.log')if n=='wind-camera']
 for k in ['deferCandidates','deferEmpty','deferOffscreen','deferRows']:a[k+'_sum']=sum(int(x[k])for x in r)
 out['runs'][name]=a
a=out['runs'];out['AB_reduction_percent']=100*(1-a['B7']['seconds']/a['A5']['seconds'])
if 'D5' in a:
 out['BA_reduction_percent']=100*(1-a['C7']['seconds']/a['D5']['seconds'])
 out['ABBA_mean_wall_reduction_percent']=100*(1-(a['B7']['seconds']+a['C7']['seconds'])/(a['A5']['seconds']+a['D5']['seconds']))
g=P/'growth7'
if (g/'raw.sha256').exists():
 assert (g/'raw.sha256').read_bytes()==(old/'growth5.raw.sha256').read_bytes()
 out['growth']={'exact_report_rows':exact(old/'growth5.log',g/'native.log'),'exact_metric_keys':len(keys),'exact_saved_rgb':len((g/'raw.sha256').read_text().splitlines()),'peak_rss_bytes':int(re.search(r'peakRSSKiB=(\d+)',(g/'native.log').read_text())[1])*1024}
 assert out['growth']['peak_rss_bytes']<256000000
(P/'proof.json').write_text(json.dumps(out,indent=2));print(json.dumps(out,indent=2))
