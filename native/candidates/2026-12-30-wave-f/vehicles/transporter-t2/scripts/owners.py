from parts import *
W={(0,0):3,(0,1):4,(0,2):2,(0,3):1,(1,0):3,(1,1):1,(1,2):4,(1,3):2}
N=['Body','Wheel.Front.Left','Wheel.Rear.Left','Wheel.Front.Right','Wheel.Rear.Right']
def classify(k,g):
 w=W.get((k,g),0);gl=(1 if g==4 else 2) if k==17 else 0;paint=k==8;seat=k==11 and g in (6,7,8,9)
 role='Wheel.Tyre' if k==0 else 'Wheel.SourceCover' if k==1 else 'Lamp.Cover' if k in (2,3) else 'Windscreen.Laminate' if gl==1 else 'Pane.TintFilm' if gl else 'Cabin.Seat' if seat else 'Cabin.Steering' if k==11 and g==1 else 'Cabin.SourceInterior' if k==11 else 'Body.Paint' if paint else 'Body.ContrastWhite' if k==7 else 'Lamp.Emitter' if k>=100 else 'Body.SourceTrim'
 return N[w],role,w,gl,paint,seat,True
def off(d,k):return (0,0,0)
def bxyz(v):return(v[0],-v[2],v[1])
