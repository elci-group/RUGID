import json,pathlib
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
import numpy as np
from PIL import Image
D=pathlib.Path(__file__).parent
j=json.load(open(D/'kerb-audit.json'))
sel=[r for r in j['rows'] if r['status']=='SOURCE_KERB_AND_ROLE_ADJACENCY_DIAGNOSTIC_ONLY']
plt.rcParams.update({'font.family':'DejaVu Sans','text.color':'#e4ecf5','axes.labelcolor':'#9bb1c6','xtick.color':'#9bb1c6','ytick.color':'#9bb1c6','axes.edgecolor':'#506375','font.size':10})
fig=plt.figure(figsize=(15,11),dpi=120,facecolor='#101c28');gs=fig.add_gridspec(4,2,height_ratios=[.53,1.4,1,1],width_ratios=[1.2,1],left=.05,right=.95,bottom=.035,top=.94,hspace=.48,wspace=.2)
fig.text(.05,.965,'TEEF • Source-owned boarding-edge diagnostic / Wave 10',fontsize=22,fontweight='bold')
fig.text(.05,.94,'Recovered exact historical native kerbs and surfaces — not a real-world survey or bus-stop placement.',fontsize=11,color='#a8bcce')
summary=fig.add_subplot(gs[0,:]);summary.axis('off')
for n,(value,label) in enumerate([('25,922','source kerb segments'),('69,177','browser source faces matched'),('9 / 381','edge diagnostics only'),('0.106 m','native model rise'),('0','production placements')]):
 x=(n+.5)/5
 summary.text(x,.62,value,fontsize=25,fontweight='bold',ha='center',color='#68d4bb')
 summary.text(x,.2,label,fontsize=10,ha='center')
ax=fig.add_subplot(gs[1,0],facecolor='#172535');pts=np.array([r['xz'] for r in j['rows']]);ax.scatter(pts[:,0],-pts[:,1],s=3,color='#547088',alpha=.6,label='All stop anchors')
l=[r for r in j['rows'] if r['nearest_source_kerb_distance_m']<=6];a=np.array([r['xz'] for r in l]);ax.scatter(a[:,0],-a[:,1],s=15,color='#e9a85c',label='Within 6 m of exact source kerb')
a=np.array([r['xz'] for r in sel]);ax.scatter(a[:,0],-a[:,1],s=29,color='#68d4bb',label='Nine diagnostics')
for x,y in a:ax.scatter(x,-y,s=50,edgecolor='#68d4bb',facecolor='none',lw=.8)
ax.set_title('Actual native X/Z source coverage',loc='left',fontweight='bold',color='#e4ecf5');ax.set_aspect('equal',adjustable='datalim');ax.grid(alpha=.15);ax.legend(loc='upper right',fontsize=8,facecolor='#172535',labelcolor='#e4ecf5',framealpha=.9);ax.set_xlabel('Native X (m)');ax.set_ylabel('−native Z (m)')
ax2=fig.add_subplot(gs[1,1],facecolor='#172535');r=sel[0];p0=np.array(r['xz']);q=np.array([s['xz'] for s in r['chain_samples']]);pbase=q[2];q=q-pbase
ax2.plot(q[:,0],-q[:,1],color='#e4ecf5',lw=2,label='Exact 3 m chain')
for s in r['chain_samples']:
 for v in s['side_samples']:
  x,y=np.array(v['xz'])-pbase;ax2.scatter(x,-y,color='#68d4bb' if v['side_offset_m']>0 else '#e9a85c',s=18)
ax2.scatter(*((p0-pbase)*[1,-1]),s=50,marker='*',color='#e4ecf5',label='Observed point ID')
ax2.scatter([],[],label='Exclusive pavement role33',color='#68d4bb');ax2.scatter([],[],label='Exclusive carriageway role31',color='#e9a85c')
ax2.set_aspect('equal',adjustable='datalim');ax2.grid(alpha=.15);ax2.set_title('Dalston Q1 • actual source-side probes',loc='left',fontweight='bold',color='#e4ecf5');ax2.legend(loc='upper left',fontsize=8,facecolor='#172535',labelcolor='#e4ecf5')
for z,(idx,title) in enumerate([(20848,'Dalston Junction Q1'),(7083,'Mare Street / Victoria Park Rd R')],start=2):
 ax=fig.add_subplot(gs[z,:]);ax.axis('off');im=Image.open(D/f'curb-native-{idx}.jpg');ax.imshow(im)
 ax.set_title(title+' — native 720p source surfaces only, Luminar ON',loc='left',fontweight='bold',color='#e4ecf5',fontsize=11)
 ax.text(.25,.02,'CURBS OFF • CONTROL',ha='center',transform=ax.transAxes,fontsize=9,backgroundcolor='#101c28')
 ax.text(.75,.02,'EXACT CURB FACES ON',ha='center',transform=ax.transAxes,fontsize=9,backgroundcolor='#101c28')
fig.text(.05,.008,'Original browser export omitted vertical curb faces. Native recovered geometry is unsurveyed; no boarding cage, shelter, road paint, full-scene or PS4 qualification.',fontsize=9,color='#a8bcce')
fig.savefig(D/'TEEF-Municipal-Source-Kerb-Wave10.jpg',facecolor=fig.get_facecolor(),pil_kwargs={'quality':90})
