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
out={}
for ref,can in [('incremental3','visibility4'),('paired5-incremental3','paired5-visibility5'),('clean5-incremental3','clean5-visibility5')]:
 if not (P/(can+'.raw.sha256')).exists():continue
 assert(P/(ref+'.raw.sha256')).read_bytes()==(P/(can+'.raw.sha256')).read_bytes()
 rr,cc=stats(P/(ref+'.log')),stats(P/(can+'.log'));out[can]={'exact_report_rows':exact(P/(ref+'.log'),P/(can+'.log')),'exact_metric_keys':len(keys),'exact_saved_native_rgb':len((P/(ref+'.raw.sha256')).read_text().splitlines()),'reference':rr,'candidate':cc,'wall_reduction_percent':100*(rr['seconds']-cc['seconds'])/rr['seconds'],'leaf_path_median_reduction_percent':100*(rr['median_ms']['leafMs']-cc['median_ms']['leafMs'])/rr['median_ms']['leafMs'],'hash_median_reduction_percent':100*(rr['median_ms']['hashMs']-cc['median_ms']['hashMs'])/rr['median_ms']['hashMs']}
g=Path('/tmp/foliage-incremental-1112/v3-growth');assert (g/'raw.sha256').read_bytes()==(P/'growth5.raw.sha256').read_bytes()
out['growth']={'exact_report_rows':exact(g/'native.log',P/'growth5.log'),'exact_metric_keys':len(keys),'exact_saved_rgb':len((P/'growth5.raw.sha256').read_text().splitlines())}
(P/'proof.json').write_text(json.dumps(out,indent=2));print(json.dumps(out,indent=2))
