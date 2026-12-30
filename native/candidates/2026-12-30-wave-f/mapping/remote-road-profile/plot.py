import pathlib,csv,json,os
os.environ['MPLCONFIGDIR']='/tmp/luna-wave12-root/mpl'
import matplotlib;matplotlib.use('Agg')
import matplotlib.pyplot as plt
import numpy as np
from collections import defaultdict
P=pathlib.Path(__file__).resolve().parent;rows=json.loads((P/'remote-profile-register.json').read_text());g=defaultdict(list)
for r in csv.DictReader(open(P/'centreline-samples.csv')):g[(r['usrn'],int(r['source_component']))].append((float(r['chainage_in_component_m']),float(r['ground_ODN_m']),float(r['dsm_minus_dtm_m'])))
fig,axs=plt.subplots(2,2,figsize=(12,7),constrained_layout=True);fig.patch.set_facecolor('#f6f8f9')
for i,r in enumerate(rows):
 u=r['usrn'];a,b=axs[i];offset=0
 for (uid,c),vals in sorted(g.items()):
  if uid!=u:continue
  x,z,h=np.array(vals).T;a.plot(offset+x,z,color='#107a87',lw=1.1);b.plot(offset+x,h,'o-',ms=3,lw=.7,alpha=.7,color='#4979a1');offset+=x[-1]+10
 a.set(title=f"{r['name']} • {r['stations_count']} source stations",xlabel='Source-component station distance (m)',ylabel='Ground height (m ODN)');a.grid(alpha=.2);b.set(title=f"Surface above ground • {r['paired_grid_valid_pixels']:,} paired cells",xlabel='Source-component station distance (m)',ylabel='DSM − DTM (m)');b.axhline(-.15,color='#b33430',ls='--',lw=.8);b.grid(alpha=.2)
fig.suptitle('LUNA / Wave 18 · verified historical point references + remote data',fontsize=16,fontweight='bold')
fig.savefig(P/'Luna-Wave18-Profile-QA.png',dpi=120)
