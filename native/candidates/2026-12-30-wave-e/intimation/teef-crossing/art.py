"""New trial meshes in the existing TEEF (3*f32 + RGBA8 per vertex) transport."""
from pathlib import Path
import math,struct,gzip,random,json
from math import sin,cos,pi
P=Path(__file__).resolve().parent/'dist/assets';mesh=bytearray();sizes={}
def tri(a,b,c,color):
 for v in (a,b,c):mesh.extend(struct.pack('<3f4B',*v,*color))
def quad(a,b,c,d,color):tri(a,b,c,color);tri(c,d,a,color)
def box(x,y,z,w,h,d,col):
 pts=[(x+w*i,y+h*j,z+d*k) for i in (0,1) for j in(0,1) for k in (0,1)]
 for a,b,c,e in [(0,1,3,2),(4,6,7,5),(0,4,5,1),(2,3,7,6),(0,2,6,4),(1,5,7,3)]:quad(pts[a],pts[b],pts[c],pts[e],col)
def sphere(x,y,z,rx,ry,rz,col,lat=9,lon=16):
 for i in range(lat):
  for j in range(lon):
   v=lambda a,b:(x+rx*cos(a)*cos(b),y+ry*sin(a),z+rz*cos(a)*sin(b))
   a=pi*(i/lat-.5);b=pi*((i+1)/lat-.5);c=2*pi*j/lon;d=2*pi*(j+1)/lon
   if i!=0:tri(v(a,c),v(b,d),v(a,d),col)
   if i!=lat-1:tri(v(a,c),v(b,c),v(b,d),col)
def beam(a,b,ra,rb,col,n=8):
 dv=[b[i]-a[i] for i in range(3)];l=math.hypot(*dv)
 if l==0:return
 axis=[v/l for v in dv];u=[axis[1],-axis[0],0] if abs(axis[2])<.8 else [0,axis[2],-axis[1]];h=math.hypot(*u);u=[v/h for v in u];v=[axis[1]*u[2]-axis[2]*u[1],axis[2]*u[0]-axis[0]*u[2],axis[0]*u[1]-axis[1]*u[0]]
 def at(q,r,t):return [q[i]+r*(u[i]*cos(t)+v[i]*sin(t)) for i in range(3)]
 for k in range(n):
  g=2*pi*k/n;t=2*pi*(k+1)/n;quad(at(a,ra,g),at(b,rb,g),at(b,rb,t),at(a,ra,t),col)
  if ra:tri(a,at(a,ra,g),at(a,ra,t),col)
  if rb:tri(b,at(b,rb,t),at(b,rb,g),col)
def torus(x,y,z,rx,rz,r,col,n=24):
 for j in range(n):
  a=j*2*pi/n;b=(j+1)*2*pi/n;beam((x+rx*cos(a),y,z+rz*sin(a)),(x+rx*cos(b),y,z+rz*sin(b)),r,r,col,5)
def save(name):
 global mesh
 sizes[name]=len(mesh)//48;(P/(name+'.bin.gz')).write_bytes(gzip.compress(mesh,6,mtime=0));mesh=bytearray()
con=(160,154,133,33);dark=(51,64,59,22);iron=(76,87,84,23);steel=(158,173,161,24);teal=(57,204,199,18);coral=(255,126,77,18);amber=(249,184,73,18);chalk=(221,223,192,18);signal=(194,244,112,18);aub=(85,52,65,19);obs=(40,45,54,19);violet=(180,105,217,19)
# Industrial undercroft: walls make a real enclosure; near wall drawn as a cutaway curb.
box(-12,-.23,-9,30,.19,32,(99,110,103,26))
box(-3.1,-.04,-2.2,6.2,.11,14.7,(112,119,111,33))
box(2.55,0,-1.88,.29,3.45,13.35,(171,132,100,28))
box(-2.78,0,11.12,5.62,2.95,.28,(119,129,114,33))
box(-2.78,0,-1.88,5.62,.71,.23,(142,150,137,33))
for i in range(11):
 z=-1.75+1.23*i
 box(2.38,.03,z,.19,3.51,.16,dark);box(2.35,2.9,z,.08,.23,.18,amber)
 for j in [0,.85,1.7,2.55]:box(2.34,j+.12,z+.025,.08,.09,.10,steel)
for y in [.22,.56,2.65,3.4]:box(2.25,y,-1.8,.16,.09,13.2,iron)
for z in [-.8,2.6,6.8,9.7]:
 box(2.21,2.1,z,.17,.27,.90,obs);box(2.17,2.16,z+.09,.045,.12,.7,chalk);beam((2.41,2.9,z),(1.64,3.27,z),.04,.04,steel)
for j in range(5):
 z=-1.6+j*2.45;box(-2.09,.07,z,4.18,.035,2.41,con)
 for x in [-2.02,1.98]:box(x,.105,z+.06,.05,.008,2.28,amber)
for j in range(29):
 z=-1.38+.41*j
 for side in (-1,1):
  x=side*1.04
  box(x-.045,.10,z,.09,.018,.20,signal if j>23 else chalk)
# Corridor plus encounter aperture. Near-side posts do not hide the subject.
for side in (-1,1):
 x=side*1.26
 for z in [2.95,4.05,5.15,6.25,7.35]:
  box(x-.16,.1,z-.14,.32,.20,.28,(125,133,119,32));box(x-.048,.29,z-.04,.096,.58,.09,dark);box(x-.052,.76,z-.048,.105,.09,.10,amber)
 for y in [.48,.68]:beam((x,y,2.95),(x,y,7.35),.022,.022,steel,6)
for x in (-.94,.94):
 box(x-.12,.10,9.14,.24,2.37,.25,dark);box(x-.09,1.18,9.09,.18,1.15,.05,signal);box(x-.17,.12,9.07,.34,.17,.38,steel)
box(-1.06,2.39,9.14,2.12,.26,.25,dark);box(-.92,2.44,9.10,1.84,.075,.048,signal)
# Chevron paint on floor, start/exit bands.
for z in [.9,2.2,7.65,8.55]:
 for x in (-.38,.38):
  for sg in (-1,1):quad((x,.119,z+.12),(x+sg*.19,.119,z-.12),(x+sg*.11,.119,z-.13),(x,.119,z+.025),signal if z>7 else chalk)
for x in [-2.3,-1.7,1.7,2.3]:
 box(x-.13,.08,10.5,.26,.7,.27,iron);box(x-.14,.61,10.48,.28,.14,.31,amber)
# Back-wall graphic slats, vented gratings, compact bulkheads and storage cages.
for z in [-.2,4.28,8.0]:
 box(2.20,.70,z,.13,1.20,1.06,obs)
 for j in range(12):box(2.14,.76+j*.088,z+.045,.075,.032,.94,steel)
for z in [0.1,5.9,10.12]:
 for y in [.54,1.31,2.21]:beam((2.17,y,z),(2.17,y,z+.8),.035,.035,amber)
for j in range(6):box(-2.73,.05,j*1.82-1.8,.15,.24,1.74,(113,126,118,33))
save('chamber')
# Skitter: layered articulated beetle mantle, translucent-looking eyes, six jointed feet and feelers.
sphere(0,.31,0,.29,.22,.45,(71,88,83,22));sphere(0,.39,-.08,.23,.22,.33,(183,83,60,19))
for s in [-1,1]:
 sphere(s*.12,.43,.02,.15,.14,.325,(226,117,63,19),7,14)
 sphere(s*.084,.32,-.40,.065,.063,.074,signal)
 for j,z in enumerate([-.20,.00,.18]):
  a=(s*.18,.28,z);b=(s*(.42+.035*j),.19,z+.10);c=(s*(.52+.045*j),.025,z-.08)
  beam(a,b,.045,.035,obs);beam(b,c,.035,.012,coral);sphere(*b,.052,.049,.054,amber,5,8)
 beam((s*.08,.36,-.35),(s*.18,.49,-.52),.019,.006,amber);beam((s*.18,.49,-.52),(s*.25,.45,-.62),.009,.003,amber)
for z in [-.15,.0,.15,.29]:beam((-.07,.54,z),(.07,.54,z),.015,.015,amber)
save('skitter')
# Bulwark: broad horned tortoise/armadillo, segmented dorsal armour plates and massive planted pads.
sphere(0,.63,0,.68,.51,.80,(99,82,80,19));sphere(0,.85,.06,.68,.46,.73,(138,75,52,19));sphere(0,.57,-.70,.32,.25,.38,(124,89,70,19))
for s in (-1,1):
 sphere(s*.19,.65,-.99,.07,.055,.045,amber)
 beam((s*.26,.61,-.82),(s*.42,.82,-1.13),.12,.012,(232,205,148,18))
 for z in [-.53,.46]:
  sphere(s*.49,.37,z,.23,.30,.24,(92,76,68,22));sphere(s*.55,.125,z-.06,.24,.12,.29,(73,69,66,22))
  for j in [-1,0,1]:beam((s*.55+j*.088,.12,z-.22),(s*.55+j*.095,.055,z-.41),.039,.005,(207,177,122,19))
for k in range(6):
 z=-.57+k*.23;scale=max(.38,1-abs(z-.04)*.72)
 for s in (-1,1):
  sphere(s*.24,.96+scale*.11,z,.28*scale,.19,.18,(161+k*5,94+k*4,71,19),6,10)
 beam((0,1.10,z),(0,1.24+scale*.13,z+.08),.084,.008,amber)
beam((0,.50,.59),(0,.32,1.13),.18,.035,(124,86,67,19));save('bulwark')
# Blink wisp: hovering lantern body, luminous ribs and trailing flex tendrils.
sphere(0,.94,0,.37,.48,.33,(85,88,113,19));sphere(0,.98,-.03,.23,.34,.23,(230,137,197,18))
for j in range(9):
 a=2*pi*j/9;x=.32*cos(a);z=.29*sin(a);beam((x*.24,1.40,z*.24),(x,.97,z),.038,.049,violet);beam((x,.97,z),(x*.45,.53,z*.45),.049,.013,(173,111,182,19))
 pts=[(x*.5,.56,z*.5),(x*.65,.40,z*.76),(x*.4,.26,z*.5+.07),(x*.7,.075,z*.62+.12)]
 for k in range(3):beam(pts[k],pts[k+1],.025-k*.005,.02-k*.005,teal)
torus(0,.95,0,.4,.35,.023,amber);save('wisp')
# Defensive artefacts with build detail; caster-neutral mesh profile for the alias is also an inert test instrument.
for i in range(4):
 if i==0:
  for j in range(7):
   a=(j-3)*.21;x=sin(a)*.29;box(x-.036,.10+abs(j-3)*.012,-cos(a)*.13,.068,.36-abs(j-3)*.045,.05,teal if j%2==0 else steel)
  beam((-.19,.14,-.11),(.19,.14,-.11),.032,.032,obs)
 elif i==1:
  for j in range(3):torus(0,.13+j*.11,0,.19-j*.018,.17,.025,teal if j%2==0 else steel)
  beam((0,.04,0),(0,.45,0),.035,.023,amber)
 elif i==2:
  for j in range(4):beam((0,.10+j*.085,0),(0,.14+j*.085,0),.18-j*.018,.11-j*.012,teal if j%2==0 else steel,14)
  beam((0,.02,0),(0,.50,0),.037,.03,amber)
 else:
  box(-.13,.08,-.12,.26,.30,.24,steel);box(-.14,.20,-.13,.28,.05,.26,teal)
 save(['foldshield','spindle','chime','replica'][i])
# A closed thin disc-ring: translucent appearance not assumed by the opaque TEEF material pass.
torus(0,.025,0,.89,.85,.012,coral,44);save('field-ring');torus(0,.028,0,.33,.31,.018,teal);save('defense-ring')
(P/'art-receipt.json').write_text(json.dumps(sizes,indent=2))
