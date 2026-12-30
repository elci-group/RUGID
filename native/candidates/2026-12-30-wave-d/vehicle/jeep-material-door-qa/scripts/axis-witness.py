from parts import *
D,groups=load();F=(ROOT/'native/axis-qa/witness.bin').open('wb')
for k,g,ts,lo,hi,a,fs,mi in groups:
 # Determine joint from original group bounds versus nearest glTF wheel node; explicitly disqualify spare/carriage.
 isrolling=k in (0,1) and g<4;tags={'Wheel_Front_Left':1,'Wheel_Rear_Left':2,'Wheel_Front_Right':3,'Wheel_Rear_Right':4}
 mid=[(u+v)*.5 for u,v in zip(lo,hi)];joints=[(sum((mid[i]-n['translation'][i])**2 for i in range(3)),tags[n['name']]) for n in D['nodes'] if n['name'] in tags];wid=min(joints)[1] if isrolling else 0
 for j in ts:
  row=[q for i in (fs[j][0],fs[j][2],fs[j][1]) for q in a['POSITION'][i]]
  F.write(struct.pack('<I9f',wid,*row))
F.close()
