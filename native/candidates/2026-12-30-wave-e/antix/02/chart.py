import csv,pathlib,json
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
P=pathlib.Path(__file__).parent
q=json.loads((P/'qualification.json').read_text())
def rows(i):return list(csv.DictReader((P/f'r{i}/reviews.csv').open()))
fig, (ax,bx)=plt.subplots(2,1,figsize=(12,6.5),gridspec_kw={'height_ratios':[1.4,1]},layout='constrained',facecolor='#101b23')
for a in [ax,bx]:
 a.set_facecolor('#14242e');a.tick_params(colors='#b8cbd3');a.spines[:].set_color('#35505c');a.grid(alpha=.16,color='#80a6b0')
for j,(n,label,col) in enumerate([(0,'Predictable flat ground','#5bd2a5'),(1,'Complex observed terrain','#f7b267'),(7,'Flat, uncertain observation','#78a8e0')]):
 a=rows(n); ts=[int(x['tick'])/60 for x in a if x['review']=='local']
 ax.eventplot(ts,lineoffsets=2-j,linelengths=.65,linewidths=2.2,colors=col)
ax.set_yticks([2,1,0],['Predictable','Complex terrain','Uncertain']);ax.set_ylim(-.6,2.6);ax.set_xlim(0,13.4);ax.set_xlabel('Simulated time (seconds)',color='#b8cbd3')
ax.set_title('A. Actual native local reevaluations',loc='left',color='white',fontweight='bold')
# early cue event timeline
bx.set_xlim(0,.85);bx.set_ylim(-.5,.5);bx.axvspan(.25,.45,color='#f7b267',alpha=.19);bx.axvline(.25,color='#f7b267',lw=2);bx.axvline(.45,color='#5bd2a5',lw=2)
bx.plot([0,.45],[0,0],color='#78a8e0',linewidth=6,solid_capstyle='butt');bx.plot([.45,.85],[0,0],color='#5bd2a5',linewidth=6,solid_capstyle='butt')
bx.text(.125,.20,'Right intent',ha='center',color='#cbdcec',fontsize=12);bx.text(.65,.20,'Left intent',ha='center',color='#99e3bc',fontsize=12)
bx.text(.25,-.23,'Cue received\n0.25 s',ha='right',color='#f7b267');bx.text(.45,-.23,'Reevaluated\n0.45 s',ha='left',color='#5bd2a5')
bx.set_yticks([]);bx.set_xlabel('Simulated time (seconds)',color='#b8cbd3');bx.set_title('B. Observed change: 200 ms processing delay',loc='left',color='white',fontweight='bold')
fig.suptitle('RUGID ANTIX 0.2  |  ADAPTIVE COGNITIVE CADENCE',color='white',fontweight='bold',fontsize=17)
fig.savefig(P/'Antix-Cadence.png',dpi=120,facecolor=fig.get_facecolor())
