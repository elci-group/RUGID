from pathlib import Path
import gzip,json,numpy as np,matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
from matplotlib.collections import PolyCollection
D=json.load(open('owned-pavement-audit.json'));B=gzip.decompress(Path('/tmp/hackney-luminar-p0-stage/dist/assets/world.bin.gz').read_bytes())
a=np.frombuffer(B,dtype=np.dtype([('xyz','<f4',3),('rgba','u1',4)])).reshape(-1,3)
r=[x for x in D['rows'] if x['marker_preview_candidate_y'] is not None]
fig,axs=plt.subplots(2,2,figsize=(11,8),facecolor='#eef3f4')
start,end=D['summary']['source_ranges']['routeSurface'];v=a['xyz'][start:end];role=a['rgba'][start:end,0,3];lo=v.min(axis=1);hi=v.max(axis=1)
for ax,x in zip(axs.flatten(),r):
 e,n=x['x'],x['z'];keep=(lo[:,0]<=e+2.5)&(hi[:,0]>=e-2.5)&(lo[:,2]<=n+2.5)&(hi[:,2]>=n-2.5)
 c={33:'#87c4b1',31:'#9aabb4',26:'#edc58c',38:'#d8d3cd'};p=v[keep][:,:,[0,2]]-[e,n]
 ax.add_collection(PolyCollection(p,facecolors=[c[int(k)] for k in role[keep]],edgecolors='#5a686b',linewidths=.35))
 ax.scatter([s['dx'] for s in x['support_probes']],[s['dz'] for s in x['support_probes']],c='#e65a25',s=15,zorder=4)
 ax.scatter(0,0,marker='+',c='#122d40',s=120,zorder=5)
 ax.set(xlim=(-2.5,2.5),ylim=(-2.5,2.5),aspect='equal',xlabel='local east offset (m)',ylabel='local south offset (m)',title=x['name']+'\n'+x['atco']+'  source Y '+format(x['marker_preview_candidate_y'],'.3f')+' m')
 ax.grid(alpha=.15)
fig.suptitle('Four source-pavement marker previews / 381 stop anchors',fontweight='bold',fontsize=19)
fig.text(.5,.025,'Green: actual source-owned route pavement. Orange: nine verified support probes. Diagnostic markers only; real kerb/shelter placement held.',ha='center',fontsize=9)
plt.tight_layout(rect=[0,.05,1,.92]);plt.savefig('TEEF-Bus-Stop-Owned-Pavement-W09.png',dpi=160)
