from pathlib import Path
import hashlib,json,sys
D=Path(__file__).resolve().parent
src=Path(sys.argv[1]);out=Path(sys.argv[2]);out.mkdir(parents=True,exist_ok=True)
reg=json.loads((D/'proof/registration.json').read_text())
bank=bytes(Path(sys.argv[3]).read_bytes()[40+3*16384:40+4*16384])
assert len(bank)==16384
f=2166136261
for b in bank:f=((f^b)*16777619)&0xffffffff
rows=[]
for points in reg['uv_traces']:
 assert len(points)<=6
 rows.append('  {'+str(len(points))+', {'+', '.join('{'+f'{u:.8f}f,{v:.8f}f'+'}' for u,v in points)+'}},')
expected=', '.join(f'0x{x:02x}' for x in bytes.fromhex(reg['raw_record_hex']))
(out/'east-plough-masonry.hpp').write_text('''#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
namespace teef_plough {
constexpr uint32_t Owner=0x80000386u;
constexpr size_t Edge=4;
constexpr int Tagged=0x5031;
constexpr unsigned BrickPage=3;
constexpr unsigned char Record[]={'''+expected+'''};
inline bool exactRecord(uint32_t id,const unsigned char* data,size_t count) {
 return id==Owner&&count==sizeof(Record)&&std::memcmp(data,Record,count)==0;
}
inline bool exactBrickProfile(const uint8_t* data) {
 if(!data)return false;
 uint32_t checksum=2166136261u;
 for(size_t i=0;i<64*64*4;i++)checksum=(checksum^data[i])*16777619u;
 return checksum=='''+f'0x{f:08x}u'+''';
}
struct UV {float u,v;};
struct Panel {unsigned count;UV p[6];};
// Conservative hand-traced upper-wall brick patches, not a photograph or calibrated scan.
constexpr Panel Panels[]={
'''+ '\n'.join(rows)+'''
};
inline bool covered(float u,float v) {
 if(!(u>=.08f&&u<=.96f&&v>=.34f&&v<=.82f))return false;
 for(const auto& a:Panels){
   bool pos=false,neg=false;
   for(unsigned i=0;i<a.count;i++){
     const auto p=a.p[i],q=a.p[(i+1)%a.count];
     float c=(q.u-p.u)*(v-p.v)-(q.v-p.v)*(u-p.u);
     pos|=c>0;neg|=c<0;
     if(pos&&neg)break;
   }
   if(!pos||!neg)return true;
 }
 return false;
}
}
''')
def put(f,pairs,pin):
 s=(src/f).read_text()
 assert hashlib.sha256((src/f).read_bytes()).hexdigest()==pin, f
 for a,b in pairs:
  assert s.count(a)==1,(f,a,s.count(a))
  s=s.replace(a,b)
 (out/f).write_text(s)
put('render.hpp',[
 ('#include "east_london.hpp"','#include "east_london.hpp"\n#include "east-plough-masonry.hpp"'),
 (' bool eastBrickEnabled=false;', ''' bool eastBrickEnabled=false;
 bool eastPloughEnabled=false;
 bool enableEastPlough(bool on){
   eastPloughEnabled=on&&teef_plough::exactBrickProfile(texmatBank.tile(teef_plough::BrickPage));
   return eastPloughEnabled;
 }
 bool eastPloughActive()const{return eastPloughEnabled&&useLuminar&&texmatActive();}'''),
 ('    eastBrickEnabled=brickFlag&&std::strcmp(brickFlag,"1")==0;', '''    eastBrickEnabled=brickFlag&&std::strcmp(brickFlag,"1")==0;
    const char* ploughFlag=std::getenv("TEEF_EAST_PLOUGH_TEXMAT");
    enableEastPlough(ploughFlag&&std::strcmp(ploughFlag,"1")==0);'''),
 ('   if(!eastBrick&&(wallMaterial!=tex||!wallTexmatEligible(wallMaterial)))wallMaterial=-1;', '''   const bool eastPlough=tex==SOLID&&wallMaterial==teef_plough::Tagged&&eastPloughActive();
   if(!eastBrick&&!eastPlough&&(wallMaterial!=tex||!wallTexmatEligible(wallMaterial)))wallMaterial=-1;'''),
 ('texmatTerms(a,b,c,eastBrick?3:tex)', 'texmatTerms(a,b,c,eastBrick||eastPlough?3:tex)'),
 (' void box(V p,V x,V y,V z,V col,int tex=SOLID){',''' void eastPloughFace(V a,V b,V c,V d,V col){
   if(!eastPloughActive()){face(a,b,c,d,col);return;}
   Point l={camera(a),0,0,col},r={camera(b),1,0,col},p={camera(c),1,1,col},q={camera(d),0,1,col};
   tri(l,r,p,SOLID,.2f,teef_plough::Tagged);tri(l,p,q,SOLID,.2f,teef_plough::Tagged);
 }
 void box(V p,V x,V y,V z,V col,int tex=SOLID){'''),
 ('   if((humanTexmatActive()&&teef_human::surface(t.tex))||','   if(t.wallMaterial==teef_plough::Tagged||(humanTexmatActive()&&teef_human::surface(t.tex))||'),
 ('       if(t.tex==SOLID&&t.wallMaterial==3&&eastBrickActive()){','''       if(t.tex==SOLID&&t.wallMaterial==teef_plough::Tagged&&eastPloughActive()){
         const float u=(l.u+du*f)*depthM,v=(l.v+dv*f)*depthM;
         if(teef_plough::covered(u,v)){
           constexpr unsigned page=teef_plough::BrickPage;
           constexpr float su=11.25f/2.f,sv=13.18f/1.35f;
           const float ux=(du-u*dz)*depthM*su,vx=(dv-v*dz)*depthM*sv;
           const float uy=(clayUy-u*clayZy)*depthM*su,vy=(clayVy-v*clayZy)*depthM*sv;
           const float footprint=64.f*max(hypotf(ux,vx),hypotf(uy,vy));
           const unsigned mip=unsigned(clamp(floorf(log2f(max(1.f,footprint))),0.f,6.f));
           const float s=u*su,t0=v*sv;
           const uint8_t* opt=texmatBank.sample(page,s,t0,mip);
           if(opt){
             const float mortar=clamp((251.f-float(opt[3]))*(1.f/16.f));
             const V brick=mul(rgb0,V{1.04f,.70f,.58f});
             const V bed=mul(rgb0,V{1.00f,.91f,.79f});
             rgb0=finishTexmat(lerp(brick,bed,mortar),t.material,page,s,t0,int(mip)+4,lo/lines);
             ++wallTexmatShaded[lo/lines];
#ifdef SOL_WALL_PROBE
             wallProbeMask[i]=2;
#endif
           }
         }
       }
       if(t.tex==SOLID&&t.wallMaterial==3&&eastBrickActive()){''')
],sys.argv[4])
put('east_structures.hpp',[
 ('bool brickSouthEvidence=false;','bool brickSouthEvidence=false,eastPloughEvidence=false;'),
 ('      b.p=b.p/float(vertices);','''      b.eastPloughEvidence=teef_plough::exactRecord(b.id,v.data()+recordStart,off-recordStart);
      b.p=b.p/float(vertices);'''),
 ('       else f.face(ground[i],ground[j],roof[j],roof[i],tone*light);','''       else if(b.eastPloughEvidence&&i==teef_plough::Edge)f.eastPloughFace(ground[i],ground[j],roof[j],roof[i],tone*light);
       else f.face(ground[i],ground[j],roof[j],roof[i],tone*light);''')
],sys.argv[5])
print('Pinned page3 FNV-1a',f'{f:08x}','SHA256',hashlib.sha256(bank).hexdigest())
