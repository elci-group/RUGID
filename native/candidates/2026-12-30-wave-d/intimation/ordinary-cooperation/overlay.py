import csv,subprocess,math
C=list(csv.DictReader(open('video-cues.csv')))
E=list(csv.DictReader(open('survival-events.csv')))
def esc(s):return s.replace('\\','\\\\').replace(':','\\:').replace("'",r"\'").replace('%',r'\%')
F=['drawbox=x=0:y=0:w=iw:h=64:c=0x14222A:t=fill','drawbox=x=0:y=626:w=iw:h=94:c=0x14222A:t=fill']
def txt(s,x,y,size=20,colour='white',a=None,b=None):
 q=f"drawtext=fontfile=/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf:text='{esc(s)}':fontsize={size}:x={x}:y={y}:fontcolor={colour}"
 if a is not None:q+=f":enable='gte(t,{a:.5f})*lt(t,{b:.5f})'"
 F.append(q)
txt('RUGID  /  SURVIVAL INTIMATION',25,15,25,'0xEAF1EF')
txt('NATIVE SOURCE RIGS | 2x REVIEW | GAME RULES',790,22,16,'0xB6DAD3')
titles={0:'01   RESOURCE DUEL / ABSTRACT NON-CONTACT CONTEST',2:'02   RACE / FIRST QUALIFIED CONTACT',4:'03   CO-OPERATE / TWO CONTACTS',6:'04A   CHOICE / SELF-ONLY REWARD',7:'04B   SAME WORLD / OTHER-WELFARE WEIGHTED REWARD'}
for c in C:
 i=int(c['case']);a=int(c['begin_frame'])/24;b=int(c['end_frame'])/24;w=int(c['winner']);e=[v for v in E if int(v['case'])==i]
 txt(titles[i],24,77,20,'0xE6F2F1',a,b)
 txt('A = TAN SHIRT    B = LIGHT SHIRT',25,595,14,'0xD8E7E1',a,b)
 result='A survives' if w==0 else 'B survives' if w==1 else 'Both survive' if w==-2 else 'Neither awarded a solo token'
 terminal=int(c['terminal']);resolved=next((v for v in e if v['event'] in ('RESOLVED','SOLO_RESOLVED','COOP_RESOLVED')),None)
 res_t=a+(math.ceil(int(resolved['tick'])/5)/24 if resolved else b-a)
 end=max(a,min(res_t,b))
 if i==0:
  rounds=sorted(set(int(v['tick']) for v in e if v['event']=='CONTEST_STATE'))
  start=a;state='A points 0 / reserve 0.45     B points 0 / reserve 0.92'
  for k in rounds:
   at=a+math.ceil(k/5)/24
   txt(state,24,644,20,'0xE4ECCA',start,min(at,b))
   xs=[v for v in e if int(v['tick'])==k and v['event']=='CONTEST_STATE'];state=f"A points {float(xs[0]['value0']):.0f} / reserve {float(xs[0]['value1']):.2f}     B points {float(xs[1]['value0']):.0f} / reserve {float(xs[1]['value1']):.2f}"
   start=at
  txt(state,24,644,20,'0xE4ECCA',start,b)
  txt('Game point / reserve contest only; no physical blows simulated.',24,678,17,'0xB6DAD3',a,end)
 elif i==2:
  txt('A requests 0.78 m/s   |   B requests 0.58 m/s',24,644,20,'0xE4ECCA',a,b)
  txt('Both navigate independently to separate objective plates.',24,678,17,'0xB6DAD3',a,end)
 elif i==4:
  txt('Both source shoes must enter their plates and hold for 90 ticks.',24,644,20,'0xE4ECCA',a,b)
  txt('One actor alone cannot activate the shared exit.',24,678,17,'0xB6DAD3',a,end)
 else:
  u=next(v for v in e if v['event']=='UTILITY' and int(v['body'])==0)
  txt(f"A policy scores: solo {float(u['value0']):.2f} / shared {float(u['value1']):.2f}  ->  {u['detail']}",24,644,20,'0xE4ECCA',a,b)
  txt('Solo outcome is an abstract game-state elimination, not a physical attack.',24,678,17,'0xB6DAD3',a,end)
 txt('RESULT: '+result,24,678,20,'0xF0C878' if terminal else '0x8DE4B5',end,b)
subprocess.run(['ffmpeg','-v','error','-y','-i','raw-survival.mp4','-vf',','.join(F),'-an','-c:v','libx264','-preset','fast','-crf','31','-threads','2','-pix_fmt','yuv420p','-movflags','+faststart','RUGID-Survival-Intimation-Test.mp4'],check=True)
