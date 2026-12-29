import csv
import matplotlib
matplotlib.use('Agg')
from matplotlib import pyplot as plt
from pathlib import Path
D=Path(__file__).resolve().parent
rows=list(csv.DictReader(open(D/'proof/exercise-traces.csv')))
bg='#12212d';grid='#344858';fg='#e5eef2';gold='#e1b56e';mint='#6dd8b0';blue='#7bb8f0';pink='#ee9290'
fig,axes=plt.subplots(2,2,figsize=(13.5,8.6),facecolor=bg,sharex=False)
series=[('readiness','Readiness index',mint),('pcr','Fast reserve',gold),('glycogen','Slow reserve',blue)]
for j,(name,label,div,stop) in enumerate([('brief','Brief high-intensity exercise',1,10),('sustained','Sustained moderate exercise',60,30)]):
 data=[r for r in rows if r['scenario']==name];t=[float(r['seconds'])/div for r in data]
 for i,ax in enumerate(axes[:,j]):
  ax.set_facecolor(bg);ax.tick_params(colors=fg,labelsize=11);ax.spines[:].set_color(grid);ax.set_ylim(-.035,1.035);ax.grid(True,alpha=.23,color='#7992a3');ax.axvspan(0,stop,color='#4d6680',alpha=.18);ax.axvline(stop,color='#a6b8c6',ls='--',lw=.9)
  if i==0:
   for k,l,col in series:ax.plot(t,[float(r[k]) for r in data],label=l,color=col,lw=2.3)
   ax.set_title(label,color=fg,fontsize=15,weight='bold',pad=10)
  else:
   for k,l,col in [('central','Central effort signal',pink),('peripheral','Peripheral fatigue signal',gold),('activation','Recruitment',blue)]:ax.plot(t,[float(r[k]) for r in data],label=l,color=col,lw=2.2)
   ax.set_xlabel('Synthetic time (seconds)' if div==1 else 'Synthetic time (minutes)',color=fg,fontsize=12)
  if j==0:ax.set_ylabel('Normalized index',color=fg,fontsize=12)
  leg=ax.legend(loc='upper right',fontsize=10,frameon=False)
  for txt in leg.get_texts():txt.set_color(fg)
fig.text(.055,.945,'TRAUMA 0.5  •  VOLUNTARY EXERCISE & RECOVERY',color=mint,fontsize=15,weight='bold')
fig.text(.055,.905,'Different mechanisms, different recovery clocks',color=fg,fontsize=25,weight='bold')
fig.text(.055,.025,'Actual fixed-point simulation output. Shaded region = virtual activity. Dimensionless designer values, not measured human performance or clinical recovery.',color='#adbec9',fontsize=10.5)
fig.subplots_adjust(left=.075,right=.966,top=.83,bottom=.10,hspace=.28,wspace=.18)
fig.savefig(D/'Trauma-Exercise-Recovery.png',dpi=145,facecolor=bg);plt.close(fig)
