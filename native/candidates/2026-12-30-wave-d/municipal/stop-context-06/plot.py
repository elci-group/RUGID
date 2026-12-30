import os,json
os.environ['MPLCONFIGDIR']='/tmp/luna-wave12-root/mpl'
import matplotlib;matplotlib.use('Agg')
import matplotlib.pyplot as plt
import numpy as np
r=json.load(open('stop-height-context.json'));s=json.load(open('scheduled-activity.json'))
labels=[x['flag']+' · '+x['atco'][-5:] for x in r]
fig,ax=plt.subplots(1,2,figsize=(11,5.7),layout=None);fig.patch.set_facecolor('#f6f8f9')
for i,x in enumerate(r):
 q=x['ground_context']['four_centers_0_71m']['ground_ODN_m'];d=x['ground_context']['5m_disk']['ground_ODN_m'];h=x['ground_context']['four_centers_0_71m']['high_surface_samples']
 ax[0].plot([d['min'],d['max']],[i,i],lw=5,color='#b8d8df',solid_capstyle='round')
 ax[0].plot([q['min'],q['max']],[i,i],lw=5,color='#b05237' if h else '#167a84',solid_capstyle='round')
 ax[0].scatter(q['median'],i,c='#132e3c',zorder=3)
 ax[1].barh(i,s[x['atco']]['published_nonterminal_departures_2026_12_30'],color='#b05237' if h else '#167a84');ax[1].text(s[x['atco']]['published_nonterminal_departures_2026_12_30']+7,i,str(s[x['atco']]['published_nonterminal_departures_2026_12_30']),va='center')
for a in ax:a.set_yticks(range(len(labels)),labels);a.invert_yaxis();a.grid(axis='x',alpha=.2)
ax[0].set_title('Actual EA terrain heights near stop markers');ax[0].set_xlabel('Metres ODN · 5m disc / four nearest cells');ax[1].set_title('Published departures, 30 December 2026');ax[1].set_xlabel('Scheduled non-terminal departures (not live)');ax[1].set_xlim(0,800)
fig.suptitle('TEEF municipal • Stop height context / placement HOLD',fontsize=16,fontweight='bold')
fig.subplots_adjust(left=.17,right=.96,top=.83,bottom=.17,wspace=.41);fig.text(.5,.035,'Orange: nearby DSM return >0.5m in two of four nearest cells; not necessarily a shelter.',ha='center',fontsize=9)
fig.savefig('TEEF-Bus-Stop-Height-QA.png',dpi=120)
