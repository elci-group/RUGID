from pathlib import Path
import sys
src=Path(sys.argv[1]);dst=Path(sys.argv[2]);dst.mkdir(exist_ok=True)
r=(src/'render.hpp').read_text(); h=(src/'human-render.hpp').read_text()
def sub(s,a,b): assert s.count(a)==1,(a,s.count(a));return s.replace(a,b)
r=sub(r,'#include "human-bank.hpp"','#include "human-bank.hpp"\n#include "human-texmat.hpp"')
r=sub(r,' uint64_t texmatPixels() const{',''' bool useHumanTexmat=false;
 human_texmat::Registry humanMaterials;
 std::array<std::array<uint64_t,human_texmat::Count>,136> humanSamples{},humanLayerReads{};
 bool enableHumanTexmat(bool on){useHumanTexmat=false;if(!on)return true;useHumanTexmat=humanMaterials.build(texmatBank);return useHumanTexmat;}
 bool humanTexmatActive() const{return useHumanTexmat&&humanMaterials.ready&&texmatActive();}
 V finishHumanTexmat(V rgb0,const TexMatTerms&t,int id,float u,float v,float footprint,int band){
   auto b=humanMaterials.get(id);if(b.role==human_texmat::Unknown)return rgb0;
   const auto s=human_texmat::stack(b.role);float mod=1;unsigned read=0;
   for(auto l:{s.top,s.carrier}){human_texmat::Sample q{};const float a=(l.swap?v:u)*l.scale,c=(l.swap?u:v)*l.scale;
      if(!human_texmat::sample(texmatBank,l.page,a,c,footprint*l.scale*(l.page<=human_texmat::Rubber?64.f:16.f),q))return rgb0;
      if(l.swap)std::swap(q.nx,q.ny);mod*=1.f+l.weight*(human_texmat::response(q,t)-1.f);++read;}
   ++humanSamples[band][b.role];humanLayerReads[band][b.role]+=read;
   return rgb0*mod;
 }
 uint64_t texmatPixels() const{''')
r=sub(r,'const auto material=(tex>=50','const auto material=(humanTexmatActive()&&teef_human::surface(tex))||(tex>=50')
r=sub(r,'if((t.tex>=DIESEL_FIRST','if((humanTexmatActive()&&teef_human::surface(t.tex))||(t.tex>=DIESEL_FIRST')
a='if(teef_human::surface(t.tex)){float tu=(l.u+du*f)*depthM,tv=(l.v+dv*f)*depthM;U sample=teef_human::sample(t.tex,tu,tv);if((sample>>24)<102)continue;rgb0=mul(rgb0,pix(sample))*(1.f/255.f);}'
b='''if(teef_human::surface(t.tex)){
         const float tu=(l.u+du*f)*depthM,tv=(l.v+dv*f)*depthM;
         const auto&person=teef_human::population[(t.tex-teef_human::TEX)/128];const unsigned slot=(t.tex-teef_human::TEX)%128;
         if(slot>=person.mats.size())continue;
         if(person.mats[slot].n){U sample=teef_human::sample(t.tex,tu,tv);if((sample>>24)<102)continue;rgb0=mul(rgb0,pix(sample))*(1.f/255.f);}
         if(humanTexmatActive()){
            const float ux=(du-tu*dz)*depthM,vx=(dv-tv*dz)*depthM,uy=(clayUy-tu*clayZy)*depthM,vy=(clayVy-tv*clayZy)*depthM;
            rgb0=finishHumanTexmat(rgb0,t.material,t.tex,tu,tv,max(hypotf(ux,vx),hypotf(uy,vy)),lo/lines);
         }
       }'''
r=sub(r,a,b)
# Preserve legacy caster IDs for non-atlas solid faces; use new stable source-role ID only for draw when enabled.
h=sub(h,'const int tex=mat.n?TEX+int(who)*128+face.mat:Frame::SOLID;','const int tex=mat.n?TEX+int(who)*128+face.mat:Frame::SOLID;\n   const int drawTex=f.humanTexmatActive()?TEX+int(who)*128+face.mat:tex;')
h=sub(h,'light(face.i[2],mat,face.i[2]),tex);continue;','light(face.i[2],mat,face.i[2]),drawTex);continue;')
h=sub(h,'light(face.i[2],mat,dst[2]),tex);','light(face.i[2],mat,dst[2]),drawTex);')
(dst/'render.hpp').write_text(r);(dst/'human-render.hpp').write_text(h)
