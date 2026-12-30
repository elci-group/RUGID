from parts import *
WHEELS={g:idx for idx,gg in [(1,[75,123,124,125,129,138]),(2,[74,120,121,122,127,128]),(3,[72,112,113,114,136,137]),(4,[73,115,116,117,118,119])] for g in gg}
NAMES=['Body','Wheel.Front.Left','Wheel.Rear.Left','Wheel.Front.Right','Wheel.Rear.Right']
def classify(k,g):
 m,p=divmod(k,10); original_ref=(m in (2,3,4,6,7,8,10,11,12))
 wheel=WHEELS.get(g,0) if k==1 else 0
 owner='Door.Left' if m in (1,2,3,4,13) else 'Door.Right' if m in (5,6,7,8,14) else NAMES[wheel]
 paint=k in (0,130,140);gl=1 if (k,g)==(91,0) else 2 if k in (10,50,91) else 0
 seat=k==1 and g in (51,52,53,84,85,97,98,99)
 role='Original.SecondaryGlass' if original_ref else 'Windscreen.Laminate' if gl==1 else 'Pane.TintFilm' if gl else 'Body.Paint' if paint else 'Wheel.Tyre' if wheel and 72<=g<=75 else 'Wheel.Rim' if wheel else 'Cabin.Seat' if seat else 'Lamp.Cover' if k==90 else 'Lamp.Emitter' if m==15 else 'Cabin.Steering' if k==1 and g==86 else 'CabinOrBody.SourceAtlas'
 return owner,role,wheel,gl,paint,seat,not original_ref
def off(d,k):
 m=k//10
 return next(i['translation'] for i in d['nodes'] if i['name']==('Door_L' if m==13 else 'Door_R')) if m in (13,14) else (0,0,0)
def bxyz(v):return(v[0],-v[2],v[1])
