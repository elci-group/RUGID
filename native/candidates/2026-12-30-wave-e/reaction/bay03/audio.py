# Simple event sonification from trace and native timebase, 24fps/4 ticks.
import csv,math,random,struct,wave,sys
mode=int(sys.argv[1]);rows=list(csv.DictReader(open(f'trace-{mode}.csv')));rng=random.Random(107+mode);fps=24;ratio=fps*4;sr=24000;dur=math.ceil(len(rows)/4)/fps
events=set()
for i in range(1,len(rows)-1):
 a,b,c=rows[i-1:i+2];t=i/ratio
 for x in ('p0','p1'):
  if b[x+'s']!=a[x+'s'] and int(b[x+'s']) in (1,2,3,4,6):events.add((i,.38 if b[x+'s'] in ('2','6') else .12,145))
  if b[x+'s']=='1' and float(b[x+'y'])+1e-5<min(float(a[x+'y']),float(c[x+'y'])):events.add((i,.55,118))
 if b['ks']!=a['ks'] and b['ks'] in ('3','6'):events.add((i,.21,460))
 if b['aborting']!=a['aborting'] and b['aborting']!='-1':events.add((i,.2,310))
 if a['s2']=='0' and b['s2']!='0':events.add((i,.24,595))
 if float(a['r3'])<1.5<=float(b['r3']):events.add((i,.22,785))
 if b['window']!=a['window']:events.add((i,.17,525 if b['window']=='1' else 285))
if mode==1:events.add((1855,.22,160))
events=sorted((i/ratio,vol,p) for i,vol,p in events)
audio=bytearray();LP=0.;j=0
for n in range(round(dur*sr)):
 t=n/sr;r=rows[min(len(rows)-1,int(t*ratio))];g=float(r['gate']);LP=.979*LP+.021*rng.uniform(-1,1)
 x=.042*LP+.006*math.sin(t*2*math.pi*61)
 if 'aligning' in r and r['aligning']!='0':x+=.012*math.sin(t*2*math.pi*105)+.006*math.sin(t*2*math.pi*220)
 if 0<g<1:x+=.013*math.sin(t*2*math.pi*92)
 while j<len(events) and t-events[j][0]>.42:j+=1
 for start,vol,p in events[j:]:
  delta=t-start
  if delta<0:break
  if delta<.42:x+=vol*(.58*math.sin(2*math.pi*p*delta)*math.exp(-22*delta)+.22*math.sin(2*math.pi*(p*3.13)*delta)*math.exp(-19*delta)+.38*rng.uniform(-1,1)*math.exp(-48*delta))
 audio+=struct.pack('<h',int(max(-.95,min(.95,x))*32767))
with wave.open(f'bay-{mode}.wav','wb') as w:w.setparams((1,2,sr,0,'NONE',''));w.writeframes(audio)
