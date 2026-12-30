import csv,pathlib,json
import matplotlib;matplotlib.use('Agg')
import matplotlib.pyplot as plt
from matplotlib.patches import Rectangle
P=pathlib.Path(__file__).parent
def rows(i):return list(csv.DictReader((P/f'r{i}/live.csv').open()))
a,b,c,d=[rows(i) for i in [0,1,4,5]]
fig,(ax,bx)=plt.subplots(1,2,figsize=(12,6),layout='constrained',facecolor='#101b23')
for g in [ax,bx]:
 g.set_facecolor('#14242e');g.tick_params(colors='#b8cbd3');g.spines[:].set_color('#35505c');g.grid(alpha=.16,color='#80a6b0')
for t,col,label in [(a,'#5bd2a5','Success: prepared right'),(b,'#f7b267','Failure: prepared left')]:
 ax.plot([float(x['x']) for x in t],[float(x['z']) for x in t],c=col,lw=2.5,label=label)
ax.add_patch(Rectangle((-.12,4.87),.24,.36,color='#708a92',label='Central object'))
ax.add_patch(Rectangle((.51,4.56),2.08,.24,facecolor='#f7b267',alpha=.25,edgecolor='#f7b267',hatch='///',label='Closed portal (failure only)'))
ax.axhline(1.65,c='#9ec5df',ls='--',alpha=.6);ax.text(-2.28,1.72,'Outcome observed',color='#9ec5df')
ax.set_xlim(-2.5,2.7);ax.set_ylim(-.15,8.65);ax.set_aspect('equal');ax.set_xlabel('Lateral position (m)',color='#b8cbd3');ax.set_ylabel('Forward position (m)',color='#b8cbd3');ax.set_title('A. Actual native traversal',loc='left',color='white',fontweight='bold');ax.legend(loc='upper left',fontsize=8,facecolor='#14242e',labelcolor='white')
for t,col,label in [(a,'#5bd2a5','Prepared success'),(b,'#f7b267','Prepared failure'),(d,'#78a8e0','Reactive success'),(c,'#c193ce','Reactive failure')]:
 r=t[90:240];bx.plot([(int(x['tick'])-158)/60 for x in r],[float(x['speed']) for x in r],color=col,lw=2.2,label=label)
bx.axvline((100-158)/60,color='#9ec5df',ls=':');bx.axvline(0,color='white',ls='--');bx.axvspan(0,.2,color='#78a8e0',alpha=.13)
bx.text(-.96,.40,'Both branches\nready',color='#9ec5df',ha='center');bx.text(.02,.16,'Reactive waits\n200 ms',color='#bcd9f2');bx.set_ylim(0,1.05);bx.set_xlim(-1.15,1.35);bx.set_xlabel('Seconds relative to outcome',color='#b8cbd3');bx.set_ylabel('Accepted root speed (m/s)',color='#b8cbd3');bx.set_title('B. Continuity at decision boundary',loc='left',color='white',fontweight='bold');bx.legend(loc='lower right',fontsize=9,facecolor='#14242e',labelcolor='white')
fig.suptitle('RUGID ANTIX 0.3  |  PREPARED CONTINGENCIES',fontsize=17,color='white',fontweight='bold')
fig.savefig(P/'Antix-Contingencies.png',dpi=120,facecolor=fig.get_facecolor())
