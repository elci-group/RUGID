import json,gzip,pathlib,numpy as np,matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
from matplotlib.collections import PolyCollection
P=pathlib.Path(__file__).parent;B=pathlib.Path('/tmp/hackney-luminar-p0-stage/dist/assets')
q=json.loads((P/'route-proof.json').read_text());v=np.frombuffer(gzip.decompress((B/'world.bin.gz').read_bytes()),dtype=np.dtype([('xyz','<f4',3),('rgba','u1',4)])).reshape(-1,3)
s,e=q['source_range'];pv=v['xyz'][s:e][v['rgba'][s:e,0,3]==33][:,:,[0,2]];roads=v['xyz'][s:e][v['rgba'][s:e,0,3]==31][:,:,[0,2]]
plt.rcParams.update({'font.family':'DejaVu Sans','font.size':10,'text.color':'#dbe6f1','axes.labelcolor':'#afc4d4','xtick.color':'#93a7b9','ytick.color':'#93a7b9'})
fig=plt.figure(figsize=(13.4,9),facecolor='#101923',dpi=110);gs=fig.add_gridspec(2,2,width_ratios=[1.05,.95],height_ratios=[1,1],left=.055,right=.97,top=.87,bottom=.135,wspace=.12,hspace=.28)
fig.text(.055,.955,'TEEF • source-owned pedestrian route pilot',fontsize=24,weight='bold')
fig.text(.055,.915,'Actual current 881,678-triangle browser export | 5 independent routes • 1,935.9 m of proven surface support',fontsize=12,color='#93b7d2')
colors=['#F3B76A','#52D8D4','#AF9AFE','#89D18E','#F98AAC']
def back(ax,p0,p1):
 ax.set_facecolor('#131f2c')
 for arr,color,alp in [(roads,'#253b50',.6),(pv,'#56687a',.68)]:
  m=np.all(arr.max(1)>=p0,axis=1)&np.all(arr.min(1)<=p1,axis=1)
  ax.add_collection(PolyCollection(arr[m],facecolors=color,edgecolors='none',alpha=alp))
 ax.set_xlim(p0[0],p1[0]);ax.set_ylim(p0[1],p1[1]);ax.set_aspect('equal',adjustable='box');ax.grid(alpha=.13)
 for x in ax.spines.values():x.set_color('#405c73')
 ax.set_xlabel('Native X (m)');ax.set_ylabel('Native Z (m)')
def draw(ax,route,c,width=2.1):
 p=np.array(route['points'])[:,[0,2]];ax.plot(*p.T,color=c,lw=width);ax.scatter(*p[0],color=c,s=27,marker='o',zorder=4);ax.scatter(*p[-1],color=c,s=40,marker='s',zorder=4)
p=np.concat([np.array(r['points'])[:,[0,2]] for r in q['routes']]);ax=fig.add_subplot(gs[:,0]);back(ax,p.min(0)-80,p.max(0)+80)
for r,c in zip(q['routes'],colors):
 draw(ax,r,c);a=np.mean(np.array(r['points'])[:,[0,2]],axis=0);ax.annotate(f"{r['id'][-2:]}  {r['length_m']:.1f} m",a,color=c,xytext=(10,7),textcoords='offset points',weight='bold',fontsize=9,bbox=dict(facecolor='#122131',edgecolor='none',alpha=.7,pad=2))
ax.set_title('A  |  Five separate source components',loc='left',color='#dbe6f1',pad=13,weight='bold')
r=q['routes'][1];p=np.array(r['points'])[:,[0,2]]
ax=fig.add_subplot(gs[0,1]);back(ax,p.min(0)-15,p.max(0)+15);draw(ax,r,colors[1],1.8);ax.set_title('B  |  Longest audited route (656.0 m)',loc='left',color='#dbe6f1',pad=8,weight='bold')
ax=fig.add_subplot(gs[1,1]);ax.set_facecolor('#131f2c');p=np.array(r['points'][0:15])[:,[0,2]]
back(ax,p.min(0)-1,p.max(0)+1)
ids=np.unique(r['owner_triangles'][:14]);tris=v['xyz'][ids][:,:,[0,2]];ax.add_collection(PolyCollection(tris,facecolors='#305e70',edgecolors='#6dc9c8',alpha=.7,linewidths=.7));ax.plot(*p.T,color=colors[1],lw=2);ax.scatter(*p[1::2].T,s=22,color='#f2d883',zorder=5,label='Exact shared midpoint');ax.scatter(*p[::2].T,s=12,color='#50d8d4',zorder=5,label='Owned triangle point');ax.legend(frameon=False,labelcolor='#c8dae2',loc='best',fontsize=8);ax.set_title('C  |  Segment ownership, not road offsets',loc='left',color='#dbe6f1',pad=8,weight='bold')
fig.text(.055,.046,'2,026 supported legs • 1,013 exact portals • 718 rejected obstructed graph edges • 504,000 camera-independent pose comparisons',color='#b3cadc',fontsize=10)
fig.text(.055,.018,'Diagnostic source map, not a surveyed public navigation network or gameplay capture. No full-body gait, lower-shoe or live traffic-clearance claim.',color='#8395a8',fontsize=9)
fig.savefig(P/'TEEF-Owned-Pavement-Route-Pilot.png',facecolor=fig.get_facecolor(),dpi=110)
