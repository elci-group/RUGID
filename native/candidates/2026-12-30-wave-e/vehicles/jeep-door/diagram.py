"""Generate technical visual directly from pinned source triangle data, no synthetic vehicle outline."""
from topology import *
from PIL import Image,ImageDraw,ImageFont
import math,numpy as np
R=pathlib.Path(__file__).resolve().parent
D,a,f,q=load(SRC/'source/ThreeMojo-Wrangler.zip',SRC/'QA/ownership.json')
s=q['Door.LowerSkin__12.0L'];closed,geo,rep=solve(a,f,s,q['Body.CoatedShell__12.0fixed']);add=closed-s
I=Image.new('RGB',(1800,1200),'#152127');draw=ImageDraw.Draw(I)
fonts=lambda n,b=False:ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans'+('-Bold' if b else '')+'.ttf',n)
def T(x,y,t,n=21,col='#D9E4DC',b=False):draw.text((x,y),t,font=fonts(n,b),fill=col)
def line(x0,y0,x1,y1,c='#60766F',w=1):draw.line((x0,y0,x1,y1),fill=c,width=w)
def positions(j):return np.array([a['POSITION'][i] for i in f[j]])
# Orthographic camera from left rear? Actual glTF X forward, Y up, Z right. View
# slight rake from front to reveal exact source-thickness bands. Door remains in global datum.
def project(p):
 x,y,z=p
 return np.array([x+.56*(z+.71),y+.16*(z+.71)])
def panel(box,J,closed_panel=False,zoom=False):
 x,y,w,h=box
 draw.rectangle((x,y,x+w,y+h),fill='#233039',outline='#60766F',width=2)
 extent=(-.55,.45,.6,1.255) if not zoom else (.015,.410,.98,1.242)
 minx,maxx,miny,maxy=extent;scale=min((w-60)/(maxx-minx),(h-50)/(maxy-miny));dx=x+w/2-(minx+maxx)*scale/2;dy=y+h/2+(miny+maxy)*scale/2
 def to(p):
  q=project(p);return (dx+q[0]*scale,dy-q[1]*scale)
 # actual source front/back facets sorted by distance on Z, closest left side renders last
 group={}
 for j in sorted(J):group.setdefault(key(j,a,f),j)
 tris=list(group.values());tris.sort(key=lambda j:positions(j)[:,2].mean(),reverse=True)
 for j in tris:
  p=positions(j)
  if zoom and (p[:,0].max()<.015 or p[:,0].min()>.410 or p[:,1].max()<.98 or p[:,1].min()>1.242):continue
  cs=tuple(to(v) for v in p)
  # source geometric triangles drawn in wire technical view. In zoom, do not paint beyond the plot.
  if zoom and not all(x+4<=xx<=x+w-4 and y+4<=yy<=y+h-4 for xx,yy in cs):continue
  fill='#79A77F' if closed_panel and j in add else '#455F62'
  edge='#C5E2BA' if closed_panel and j in add else '#86A1A1'
  draw.polygon(cs,fill=fill,outline=edge,width=2)
 edges=collections.Counter(e for p in group for e in E(p))
 for e,n in edges.items():
  if n!=1:continue
  pp,qq=map(to,e)
  if zoom and not all(x<=xx<=x+w and y<=yy<=y+h for xx,yy in (pp,qq)):continue
  draw.line((pp,qq),fill='#FFB560',width=6)
 # axes miniature, same metric scale
 line(x+20,y+h-24,x+20+scale*.10,y+h-24,'#B7CEC5',3);T(x+24+scale*.10,y+h-38,'100 mm',15)
T(42,24,'TEEF / C0389     •     WAVE 06',20,'#A3BEB7',True)
T(42,65,'Exact donor geometry completes both door shells',40,'#F2F4EB',True)
T(42,128,'SOURCE TRIANGLE PROJECTION   /   Same datum and scale • Original visual mesh retained • Separate collider welded from source',18)
T(42,178,'01   PREVIOUS OWNERSHIP',26,'#F3F2E7',True)
T(913,178,'02   CORRECTED OWNERSHIP',26,'#F3F2E7',True)
panel((42,219,825,485),s);panel((913,219,825,485),closed,True)
T(55,719,'80 unique tris  •  8 open geometric edges',25,'#FFB560',True)
T(925,719,'92 unique tris  •  0 open geometric edges',25,'#9FD1A3',True)
T(42,775,'END-CLOSURE DETAIL',22,'#F0F2E8',True)
T(914,775,'COMPLETED EDGE INCIDENCE',22,'#F0F2E8',True)
panel((42,810,525,290),s,zoom=True);panel((585,810,525,290),closed,True,zoom=True)
T(1141,821,'Each source door (visual)',24,'#EEF1E6',True)
T(1141,863,'Previous 82 → corrected 96 faces',21)
T(1141,901,'Collision-only mesh: 48 vertices,',21)
T(1141,934,'138 oriented edges, 92 triangles.',21)
T(1141,976,'Both source shells positive volume',21)
T(1141,1010,'~4.42 litres each. 0 nonadjacent',21)
T(1141,1043,'surface intersection flags.',21)
line(42,1131,1738,1131,'#60766F',2)
T(42,1145,'Physical door operation still HOLD: source body/roof/hinge overlaps persist through the opening arc. No live title or PS4 claim.',20,'#D2DEC9')
I.save(R/'C0389-Wave06-Closure.jpg',quality=90,optimize=True)
