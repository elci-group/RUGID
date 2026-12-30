from pathlib import Path
from PIL import Image,ImageDraw,ImageFont
import csv,collections,gzip,io,numpy as np,matplotlib
matplotlib.use('Agg');import matplotlib.pyplot as plt
D=Path(__file__).resolve().parent
r=collections.defaultdict(list)
for x in csv.DictReader(open(D/'trace.csv')):
 if x['actor']=='8':r[int(x['fixture'])].append(x)
def arr(i,*k):return np.stack([[float(x[a]) for a in k] for x in r[i]])
fig,ax=plt.subplots(2,2,figsize=(13,8.2));fig.patch.set_facecolor('#f4f7f8');colors=['#2a7594','#e18c49']
a=ax[0,0];p=arr(1,'root_x','root_z');a.plot(p[:,0],p[:,1],label='Accepted root',color='#203844',lw=2.6)
for j,side in enumerate(('left','right')):
 q=arr(1,side+'_x',side+'_z');contact=arr(1,side+'_planted').ravel()>0
 starts=np.flatnonzero(contact&~np.r_[False,contact[:-1]]);a.scatter(q[starts,0],q[starts,1],s=26,c=colors[j],label=side+' support')
a.set_aspect('equal','datalim');a.set_title('Turn: planted foot anchors',fontweight='bold',loc='left');a.set_xlabel('x (m)');a.set_ylabel('z (m)');a.legend(loc='upper left',fontsize=8)
a=ax[0,1];t=np.arange(600)/60;p=arr(0,'root_z').ravel();a.plot(t,p,label='Accepted root',lw=2,color='#203844')
for j,side in enumerate(('left','right')):
 q=arr(0,side+'_z').ravel();a.plot(t,q,label=side+' ankle',color=colors[j],alpha=.9);a.fill_between(t,q,q+.025,where=arr(0,side+'_planted').ravel()>0,color=colors[j],alpha=.35)
a.set_title('Walk: stance holds in world space',fontweight='bold',loc='left');a.set_xlabel('Time (s)');a.set_ylabel('z (m)');a.legend(fontsize=8)
a=ax[1,0];p=arr(3,'root_z').ravel();a.plot(t,p,lw=2.5,label='Accepted root',color='#203844');a.axhline(1.35,color='#b04d42',linestyle='--',label='0.45m step begins');a.fill_between(t,1.18,1.35,color='#b04d42',alpha=.1,label='Clearance reserve');a.set_ylim(0,1.48);a.set_title('Intention refused when ordinary step infeasible',fontweight='bold',loc='left');a.set_xlabel('Time (s)');a.set_ylabel('z (m)');a.legend(fontsize=8)
a=ax[1,1]
for i,label in [(0,'Flat walk'),(1,'Turn'),(2,'Slope'),(3,'Blocked step')]:
 p=arr(i,'root_x','root_z');v=np.linalg.norm(np.diff(p,axis=0)*60,axis=1);a.plot(t[1:],v,label=label,lw=1.8)
a.set_title('Accepted speed: smooth acceleration and braking',fontweight='bold',loc='left');a.set_ylabel('m/s');a.set_xlabel('Time (s)');a.legend(fontsize=8,ncol=2)
for a in ax.ravel():a.grid(alpha=.18);a.set_facecolor('white');a.spines[['top','right']].set_visible(False)
fig.suptitle('RUGID movement intimation · neutral navigation',fontsize=22,fontweight='bold',x=.06,ha='left',y=.98)
fig.text(.06,.922,'Actual headless H09 trajectory, fitted leg lengths and stance contracts · 60 Hz intent resolution',fontsize=12,color='#374b54')
fig.subplots_adjust(top=.86,bottom=.10,left=.08,right=.97,hspace=.32,wspace=.24)
fig.text(.07,.035,'Illustrative terrain. No title deployment, physical cloth/rig force simulation or PS4 claim.',fontsize=10,color='#7b433d')
fig.savefig(D/'RUGID-Movement-Intimation-Trace.png',dpi=140)
# Native stills are emitted by the actual renderer and proof test; omit if pending.
if all((D/f'frame-{i}.ppm.gz').exists() for i in range(8)):
 im=Image.new('RGB',(1600,1110),'#17232b');d=ImageDraw.Draw(im);n='/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf';b='/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf';F=lambda s,q=False:ImageFont.truetype(b if q else n,s)
 d.text((30,20),'RUGID · Contact-aware movement intimation',font=F(38,True),fill='#eff7f7');d.text((30,72),'Actual 720p native renderer frames · H09 Dev · walk, turn and stop · Luminar/TexMat active',font=F(20),fill='#b5d7d9')
 labels=['Idle','Start / stance','Walk','Walk','Turn','Turn','Walk','Stopped'];times=[55,90,115,165,210,280,365,550]
 for i in range(8):
  x=28+(i%4)*388;y=122+(i//4)*450;d.text((x,y),f'{labels[i]} · {times[i]/60:.2f}s',font=F(22,True),fill='#e8f4f4')
  p=D/f'frame-{i}.ppm.gz';raw=gzip.decompress(p.read_bytes());src=Image.open(io.BytesIO(raw)).convert('RGB');src.save(D/f'frame-{i}.jpg',quality=92);img=src.crop((320,30,960,710));img.thumbnail((360,405),Image.Resampling.LANCZOS);im.paste(img,(x+(360-img.width)//2,y+30))
 d.text((30,1068),'Cyan/ochre markers: planted ankle targets. Actual CPU renderer, illustrative scene; no production claim.',font=F(18),fill='#c2e0df');im.save(D/'RUGID-Movement-Intimation-Native-Review.jpg',quality=93)
