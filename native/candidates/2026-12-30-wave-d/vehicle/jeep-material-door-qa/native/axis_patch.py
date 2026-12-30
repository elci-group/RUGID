"""Correct this donor's historical cooked -glTF.z into native +right at draw, after wheel-local operations.
Both fail-closed asset identity and exact old optout are kept. Retain packed geometry, source and UV audit pins."""
from pathlib import Path
D=Path(__file__).resolve().parent/'adapter'
def rep(s,a,b):
 assert s.count(a)==1,(a,s.count(a));return s.replace(a,b)
f=D/'render-piccadilly.hpp';s=f.read_text();s=rep(s,' bool jpGlass=true',' bool jpSourceAxes=true;\n bool jpGlass=true');f.write_text(s)
f=D/'multifleet.hpp';s=f.read_text()
s=rep(s,'p[j]=at+V{a.x*c-a.z*s,a.y,a.x*s+a.z*c}', 'if(jpSourceVerified&&f.jpSourceAxes)a.z=-a.z;p[j]=at+V{a.x*c-a.z*s,a.y,a.x*s+a.z*c}')
s=rep(s,'V n=cross(p[1]-p[0],p[2]-p[0]).normal();','V n=cross(p[1]-p[0],p[2]-p[0]).normal();if(jpSourceVerified&&f.jpSourceAxes)n=n*-1.f;')
s=rep(s,'f.tri(q(0),q(1),q(2),tex,.03f);','if(jpSourceVerified&&f.jpSourceAxes)f.tri(q(0),q(2),q(1),tex,.03f);else f.tri(q(0),q(1),q(2),tex,.03f);')
f.write_text(s)
f=D/'native-glass-test.cpp';s=f.read_text()
s=rep(s,'(pose?1.0f:.86f)*d', '(f->jpSourceAxes?-1.f:1.f)*(pose?1.0f:.86f)*d')
s=rep(s,'f->jpGlass=false;auto a=render','''f->jpGlass=false;
 f->jpSourceAxes=false;auto legacy=render(&car,"old handedness only",0,0,0);
 assert(hash(std::get<0>(legacy).data(),std::get<0>(legacy).size()*4)==3266873457492386110ULL);
 assert(hash(std::get<1>(legacy).data(),std::get<1>(legacy).size()*4)==7798271841338004159ULL);
 assert(std::get<2>(legacy)==6768404002027028953ULL);
 std::cout<<"PASS legacy minus-Z path actual geometry/depth/colour hashes exact."<<std::endl;
 f->jpSourceAxes=true;auto a=render''');f.write_text(s)
