import json
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
d=json.load(open('door-motion-audit.json'))['raw_source']
plt.rcParams.update({'font.size':10,'axes.facecolor':'#1a2b38','figure.facecolor':'#14222c','text.color':'#ecf4f7','axes.labelcolor':'#c7d6dc','xtick.color':'#c7d6dc','ytick.color':'#c7d6dc','axes.edgecolor':'#435561'})
fig,axes=plt.subplots(2,2,figsize=(11,6.9),sharex=True,sharey=True);fig.subplots_adjust(top=.79,bottom=.15,hspace=.37,wspace=.15)
for ax,(tag,x),color in zip(axes.flat,d.items(),['#65d7c5','#7fb5ff','#ffbc68','#ed96a7']):
 rows=x['rows'];a=[r[0] for r in rows];v=[r[2] for r in rows]
 ax.plot(a,v,color=color,lw=1.8);ax.scatter([.25],[v[1]],s=26,color='#ffffff',zorder=3)
 ax.set_title(tag.replace('Door.','DOOR ')+f"  |  first 0.25° = {v[1]} flags",loc='left',fontweight='bold',color='#ecf4f7')
 ax.set_ylim(0,122);ax.set_xlim(0,42);ax.grid(alpha=.2);ax.set_xlabel('Opening angle (degrees)' if ax in axes[1] else '')
for ax in axes[:,0]:ax.set_ylabel('New triangle pair flags')
fig.text(.07,.95,'CITROËN C3 · DOOR CLEARANCE QUALIFICATION',fontsize=10,color='#65d7c5',weight='bold')
fig.text(.07,.885,'All four door movements are held',fontsize=23,weight='bold')
fig.text(.07,.84,'1,352 discrete poses across source and evaluated geometry; all 1,344 non-zero tests flagged.',fontsize=11,color='#c7d6dc')
fig.text(.07,.045,'No geometry changes. Pair flags are discrete surface intersections, not a measurement of penetration depth or a continuous sweep.',fontsize=9,color='#c7d6dc')
fig.savefig('C3-Door-Interference-QA.png',dpi=160)
