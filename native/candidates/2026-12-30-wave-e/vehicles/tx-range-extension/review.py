import csv
from pathlib import Path
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
p=Path(__file__).resolve().parent/'proof'
def read(mode):
 rows=list(csv.DictReader((p/f'rex-{mode}.csv').open()))
 return {k:[float(c[k])for c in rows]for k in rows[0]}
def tm(d):return [x/240 for x in d['tick']]
plt.rcParams.update({'font.size':11,'axes.labelcolor':'#bcc8d9','xtick.color':'#bcc8d9','ytick.color':'#bcc8d9','axes.edgecolor':'#465970','text.color':'#edf3fa','axes.titlecolor':'#e5edf7','figure.facecolor':'#142132','axes.facecolor':'#1b2c42','grid.color':'#3c4d62'})
fig,ax=plt.subplots(2,2,figsize=(13.8,8.4),facecolor='#142132',layout='constrained')
fig.suptitle('RUGID / TEEF  •  TX series-hybrid range-extender\nNative Boing and tyre solver | illustrative control and conversion assumptions',fontsize=16,fontweight='bold')
m=read('mapped');h=read('hysteresis');f=read('fault');e=read('empty')
a=ax[0,0];a.plot(tm(m),[s*100 for s in m['soc']],color='#59d1ce',lw=2,label='Pack state of charge');a.set_ylabel('Usable charge (%)');a.set_title('A. Two clean mapped laps (99.58 s)');a.grid(True,alpha=.45);a.legend(facecolor='#24354a',edgecolor='none',labelcolor='#e5edf7',loc='upper left')
a=ax[0,1];a.plot(tm(m),[x/1000 for x in m['shaftW']],color='#f4bb63',lw=1.4,label='Generator shaft');a.plot(tm(m),[x*240/1000 for x in m['sourceDirectJ']],color='#59d1ce',lw=1.,label='Direct to traction');a.plot(tm(m),[x*240/1000 for x in m['sourcePackJ']],color='#8db6f4',lw=1.,label='Generator to pack');a.axhline(60,color='#f4bb63',ls='--',alpha=.5);a.set_ylim(0,65);a.set_ylabel('Power (kW)');a.set_title('B. Series electrical link, no second wheel force');a.grid(True,alpha=.45);a.legend(facecolor='#24354a',edgecolor='none',labelcolor='#e5edf7',loc='lower right',fontsize=9)
a=ax[1,0];a.plot(tm(h),[s*100 for s in h['soc']],color='#59d1ce',lw=2);a.axhline(24,color='#f4bb63',ls='--',label='Scenario stop threshold 24%');a.axhline(20,color='#8db6f4',ls='--',label='Scenario start threshold 20%');a.set_title('C. Parked charge hysteresis; stops at high SOC');a.set_ylabel('Usable charge (%)');a.set_xlabel('Simulated time (s)');a.grid(True,alpha=.45);a.legend(facecolor='#24354a',edgecolor='none',labelcolor='#e5edf7',loc='lower right',fontsize=9)
a=ax[1,1];a.plot(tm(f),[x/1000 for x in f['shaftW']],color='#f4bb63',lw=1.7,label='Fault-test generator shaft');a.axvspan(5,10,color='#e58f8f',alpha=.25,label='Latched fault, output zero');a2=a.twinx();a2.plot(tm(e),[x*3.6 for x in e['speed']],color='#59d1ce',lw=1.6,label='Empty-pack test speed');a2.set_ylabel('Speed (km/h)',color='#59d1ce');a2.tick_params(axis='y',colors='#59d1ce');a2.set_ylim(0,25);a.set_ylim(0,65);a.set_title('D. Separate fault and empty-pack fixtures');a.set_xlabel('Simulated time (s)');a.set_ylabel('Generator shaft (kW)',color='#f4bb63');a.grid(True,alpha=.45);lines,labels=a.get_legend_handles_labels();lines2,labels2=a2.get_legend_handles_labels();a.legend(lines+lines2,labels+labels2,facecolor='#24354a',edgecolor='none',labelcolor='#e5edf7',loc='upper right',fontsize=9)
fig.savefig(Path(__file__).resolve().parent/'TX-REX-Native-Review.png',dpi=100,bbox_inches='tight',pad_inches=.20)
