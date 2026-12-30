import csv,subprocess,itertools
from pathlib import Path
R=list(csv.DictReader(open('video-frames.csv')));S={int(r['case']):r for r in csv.DictReader(open('drive-summary.csv'))}
F=['drawbox=x=0:y=0:w=iw:h=64:c=0x14222A:t=fill','drawbox=x=0:y=626:w=iw:h=94:c=0x14222A:t=fill']
def esc(s):return s.replace('\\','\\\\').replace(':','\\:').replace("'",r"\'").replace('%',r'\%')
def tx(s,x,y,size=20,c='white',a=None,b=None):
 f=f"drawtext=fontfile=/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf:text='{esc(s)}':fontsize={size}:x={x}:y={y}:fontcolor={c}"
 if a is not None:f+=f":enable='gte(t,{a:.5f})*lt(t,{b:.5f})'"
 F.append(f)
tx('RUGID  /  INTIMATION DRIVING LAB',25,15,25,'0xEAF1EF')
tx('NATIVE SOURCE ACTOR AND CAR | 2x REVIEW',825,22,15,'0xB8D9D4')
caseTitles={0:'REFERENCE / ALL GAME CONTROL CHANNELS',1:'RESTRICTED DRIVE STROKE / 25 PERCENT',2:'STEERING CHANNEL UNAVAILABLE',3:'BRAKE CHANNEL UNAVAILABLE',4:'DOOR CHANNEL UNAVAILABLE'}
for (case,view),items in itertools.groupby(R,key=lambda a:(int(a['case']),a['view'])):
 rows=list(items);a=int(rows[0]['frame'])/24;b=(int(rows[-1]['frame'])+1)/24
 if view=='approach':
  tx('SOURCE VEHICLE APPROACH / ENTRY HOLD',24,78,21,'0xD8EACC',a,b);tx('Actual donor door positive-angle clearance failed.',24,645,20,'0xE6CCA0',a,b);tx('The source actor remains outside; no cabin entry is fabricated.',24,679,17,'0xBDDECF',a,b)
 elif view=='fixture':
  tx(caseTitles[case],24,78,21,'0xD8EACC',a,b)
  tx('INDEPENDENT OPEN FIXTURE: source rim, wrist/ankle endpoints, proxy pedals.',24,644,19,'0xE4ECCA',a,b)
  label='Required channel absent: game drive interlock / zero movement.' if case in(2,3) else 'Separate seated starting state; not a verified source cabin fit.'
  tx(label,24,679,17,'0xBDDECF',a,b)
 else:
  tx(caseTitles[case],24,78,21,'0xD8EACC',a,b);s=S[case]
  tx(f"ACTUATED MECHANICAL MODEL / peak {float(s['peak_speed']):.3f} m/s / {float(s['elapsed_s']):.2f}s",24,644,20,'0xE4ECCA',a,b)
  tx(f"Source wheel pivots + 4:1 illustrative steering column + native Boing. Cabin held.",24,679,17,'0xBDDECF',a,b)
subprocess.run(['ffmpeg','-v','error','-y','-i','raw-driving.mp4','-vf',','.join(F),'-an','-c:v','libx264','-preset','fast','-crf','31','-threads','2','-pix_fmt','yuv420p','-movflags','+faststart','RUGID-Intimation-Driving-Test.mp4'],check=True)
