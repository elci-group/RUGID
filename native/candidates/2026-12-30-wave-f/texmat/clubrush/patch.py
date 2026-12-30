from pathlib import Path
import sys,hashlib
D=Path(__file__).parent
src=Path(sys.argv[1]);assert hashlib.sha256(src.read_bytes()).hexdigest()=="7055e471cbfcdc2c629c86364cd0852b45c0390e16e5123b166ffe3a8330376b";s=src.read_text()
def one(a,b):
 global s
 assert s.count(a)==1,(a,s.count(a))
 s=s.replace(a,b)
one('#include "human-texmat.hpp"','#include "human-texmat.hpp"\n#include "clubrush.hpp"')
one('int wallMaterial=-1;};','uint8_t clubRushRole=0;int wallMaterial=-1;};')
one(' bool wallTexmatEnabled=false;', ''' bool wallTexmatEnabled=false;
 clubrush::Bank clubRushBank;
 bool useClubRushTexmat=false;
 int clubRushSubmit=-1;

#ifdef SOL_CLUBRUSH_PROBE
 std::array<std::array<uint64_t,7>,1440> clubRushSamples{};
 std::vector<uint8_t> clubRushMask;
#endif
 bool clubRushActive()const{return useClubRushTexmat&&clubRushBank.ready&&texmatActive();}
''')
# reuse exact optical math via a dedicated private-bank source
a=s.index(' V finishDieselTexmat(');b=s.index('\n std::vector<U> sky;',a)
f=s[a:b].replace('finishDieselTexmat','finishClubRushTexmat').replace('texmatBank.tile(id,m)','clubRushBank.tile(id,m)').replace('if(id>=66&&id<78) ++wheelSamples[id-66][band];','\n#ifdef SOL_CLUBRUSH_PROBE\n   if(id>=71&&id<=77) ++clubRushSamples[band][id-71];\n#endif')
s=s[:b]+f+s[b:]
one('int wallMaterial=-1){\n   if(a.p.y','int wallMaterial=-1,int clubRushRole=-1){\n   if(a.p.y')
one('normal,legacyFurniture,wallMaterial});','normal,legacyFurniture,uint8_t(clubRushRole>=71?clubRushRole:0),wallMaterial});')
one('   const auto material=role!=teef_furniture::Role::None?','''   const auto det=(b.u-a.u)*(c.v-a.v)-(b.v-a.v)*(c.u-a.u);
   const int clubRushRole=clubRushActive()&&tex==SOLID&&role==teef_furniture::Role::None&&clubRushSubmit>=71&&clubRushSubmit<=77&&std::isfinite(det)&&fabsf(det)>=1e-6f?clubRushSubmit:-1;
   const auto material=clubRushRole>=71?texmatTerms(a,b,c,clubRushRole):role!=teef_furniture::Role::None?''')
one('normal,role,wallMaterial);return;}','normal,role,wallMaterial,clubRushRole);return;}')
one('normal,role,wallMaterial);\n }','normal,role,wallMaterial,clubRushRole);\n }')
one(' void face(V a,V b,V c,V d,V col,int tex=SOLID', ''' // Source-bound role and UV override only this primitive; all normal
 // SOLID receivers, draw ordering, depth, fog and scene tint stay unchanged.
 void submitClubRush(Point a,Point b,Point c,const clubrush::Role*r,float lod=.03f){
   struct Restore{int&v;int old;~Restore(){v=old;}} restore{clubRushSubmit,clubRushSubmit};
   clubRushSubmit=-1;
   if(clubRushActive()&&r&&r->role>=71&&r->role<=77){
     clubRushSubmit=int(r->role);
     a.u=r->uv[0][0];a.v=r->uv[0][1];b.u=r->uv[1][0];b.v=r->uv[1][1];c.u=r->uv[2][0];c.v=r->uv[2][1];
   }
   tri(a,b,c,SOLID,lod);
 }
 void face(V a,V b,V c,V d,V col,int tex=SOLID''')
one('   if((humanTexmatActive()&&teef_human::surface(t.tex))','   if(t.clubRushRole>=71||(humanTexmatActive()&&teef_human::surface(t.tex))')
one('         if(texmatActive())rgb0=finishDieselTexmat(rgb0,t.material,66+t.tex-DIESEL_FIRST,u,v,footprint,lo/lines);','''         if(texmatActive())rgb0=finishDieselTexmat(rgb0,t.material,66+t.tex-DIESEL_FIRST,u,v,footprint,lo/lines);
#ifdef SOL_CLUBRUSH_PROBE
         if(!clubRushMask.empty())clubRushMask[i]=0;
#endif''')
one('       if(useFurnitureTexmat&&texmatActive()&&t.legacyFurniture!=teef_furniture::Role::None){','''       if(t.clubRushRole>=71&&clubRushActive()){
         const float u=(l.u+du*f)*depthM,v=(l.v+dv*f)*depthM;
         const float ux=(du-u*dz)*depthM,vx=(dv-v*dz)*depthM,uy=(clayUy-u*clayZy)*depthM,vy=(clayVy-v*clayZy)*depthM;
         const float footprint=64.f*max(hypotf(ux,vx),hypotf(uy,vy));
         rgb0=finishClubRushTexmat(rgb0,t.material,unsigned(t.clubRushRole),u,v,footprint,lo/lines);
       }
#ifdef SOL_CLUBRUSH_PROBE
       if(!clubRushMask.empty())clubRushMask[i]=t.clubRushRole>=71?uint8_t(t.clubRushRole):0;
#endif
       if(useFurnitureTexmat&&texmatActive()&&t.legacyFurniture!=teef_furniture::Role::None){''')
(D/'candidate/render.hpp').write_text(s)
