import csv,subprocess
R=list(csv.DictReader(open('trace-0-8.csv')))
def crossing(z):return next(int(r['tick'])/60 for r in R if float(r['z'])>=z)
def state(p):return next(int(r['tick'])/60 for r in R if int(r['phase'])==p)
stages=[(0,crossing(3.4),'01  LATERAL SLALOM / runtime route'),(crossing(3.4),crossing(7.2),'02  NARROW ASCENT / 0.46 m rise'),(crossing(7.2),state(1),'03  FIND THE ELEVATED CONTROL STATION'),(state(1),961/60,'04  ACQUIRE BOTH HAND CONTACTS'),(961/60,state(2),'05  TRANSFER BLOCK TO SOCKET'),(state(2),state(3),'06  RELEASE CONFIRMED / GATE RETRACTS'),(state(3),crossing(9.3),'07  REPLAN THROUGH OPEN GATE'),(crossing(9.3),crossing(13.3),'08  DESCEND THE NARROW DECK'),(crossing(13.3),len(R)/60+1,'09  LATERAL EXIT / REACH GOAL')]
fil=",".join(f"drawtext=text='{label}':fontfile=/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf:fontsize=19:x=25:y=663:fontcolor=white:box=1:boxcolor=0x18292c@0.96:boxborderw=9:enable='gte(t,{a:.4f})*lt(t,{b:.4f})'" for a,b,label in stages)
# Source-render captures only. Replace wide/occluded hand-task frames with the
# same deterministic tick sequence from a native side-camera capture.
frame_ticks=[int(r['tick']) for r in R if int(r['tick'])==0 or int(r['tick'])*24//60!=(int(r['tick'])-1)*24//60]
focus_idx=[i for i,t in enumerate(frame_ticks) if int(R[t]['phase'])==1]
a,b=focus_idx[0],focus_idx[-1]+1
assert len(focus_idx)==b-a
fc=f"[0:v]trim=end_frame={a},setpts=PTS-STARTPTS[pre];[1:v]setpts=PTS-STARTPTS[mid];[0:v]trim=start_frame={b},setpts=PTS-STARTPTS[post];[pre][mid][post]concat=n=3:v=1:a=0,settb=expr=1/24,setpts=N,{fil}[out]"
subprocess.run(['ffmpeg','-v','error','-y','-i','mixed-0-8.mp4','-i','focus/mixed-0-8.mp4','-filter_complex',fc,'-map','[out]', '-an','-c:v','libx264','-pix_fmt','yuv420p','-preset','fast','-crf','23','-threads','2','-movflags','+faststart','RUGID-Mixed-Traversal-0.14.mp4'],check=True)
