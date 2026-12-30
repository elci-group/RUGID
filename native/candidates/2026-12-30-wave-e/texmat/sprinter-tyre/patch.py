import pathlib,sys
p=pathlib.Path(sys.argv[1]);o=pathlib.Path(sys.argv[2])
def rep(s,a,b):
 assert s.count(a)==1,(a,s.count(a));return s.replace(a,b)
s=(p/'native/adapter/render-piccadilly.hpp').read_text()
s=rep(s,'struct Frame{','''#include "tyre-texmat.hpp"
struct Frame{
 sptyre::Atlas spTyreAtlas;int spTyre=0;static constexpr int SP_TYRE_TAG=-17080;
 std::vector<uint8_t> spTyreMask;std::array<uint64_t,1440> spTyreSamples{};
 bool enableSpTyre(int mode,const char*path=nullptr){spTyre=0;if(mode>=1&&mode<=3&&spTyreAtlas.load(path))spTyre=mode;return spTyre!=0;}
 bool spTyreActive()const{return spTyre&&useLuminar&&texmatActive()&&spSourceAxes&&spTyreAtlas.valid();}
 V finishSpTyre(V rgb0,const TexMatTerms&t,float u,float v,float footprint,int band){
   if(!std::isfinite(u)||!std::isfinite(v)||!std::isfinite(footprint))return rgb0;
   float q[6];spTyreAtlas.sample(u,v,footprint,q);
   // Source atlas normal + ORM channels. Modes 2/3 are source-channel ablations.
   V n=spTyre==3?V{0,0,1}:V{q[0],q[1],q[2]};
   const float ao=spTyre==2?1.f:q[3],rough=spTyre==2?.9f:q[4],metal=spTyre==2?0.f:q[5];
   float delta=clamp(n.dot(t.incident))-clamp(t.incident.z);
   float wide=sq(sq(clamp(n.dot(t.halfway)))),flat=sq(sq(clamp(t.halfway.z)));
   float shiny=mix(sq(sq(wide))-sq(sq(flat)),wide-flat,rough);
   float reflect=clamp(max(rgb0.x,max(rgb0.y,rgb0.z))/150.f,0.f,1.f);
   // Existing Luminar direct/indirect response; AO bounded as in legacy; metallic only modulates illustrative sheen.
   float response=(.74f+.26f*ao)*(1.f+delta*(.29f+.70f*t.direct));
   const float sheen=shiny*(1.f-rough)*reflect*t.direct*(10.f+11.f*wet)*(1.f+.5f*metal);
   ++texmatShaded[band];++spTyreSamples[band];
   return rgb0*response+V{1.f,.90f,.73f}*sheen;
 }
''')
s=rep(s,'if(!paintVisible.empty())paintVisible[i]=0;','if(!paintVisible.empty())paintVisible[i]=0;\n       if(!spTyreMask.empty())spTyreMask[i]=0;')
s=rep(s,'rgb0=finishDieselTexmat(rgb0,t.material,78+t.tex-CAR_FIRST,u,v,footprint,lo/lines);++carMaterialPixels[lo/lines];','''if(t.dltPatch==SP_TYRE_TAG&&t.tex==CAR_FIRST+2&&spTyreActive()){
          float fp=1024.f*max(hypotf(ux,vx),hypotf(uy,vy));rgb0=finishSpTyre(rgb0,t.material,u,v,fp,lo/lines);if(!spTyreMask.empty())spTyreMask[i]=1;
        }else rgb0=finishDieselTexmat(rgb0,t.material,78+t.tex-CAR_FIRST,u,v,footprint,lo/lines);
        ++carMaterialPixels[lo/lines];''')
(o/'render-piccadilly.hpp').write_text(s)
s=(p/'native/adapter/multifleet.hpp').read_text()
s=rep(s,'if(spSourceVerified&&f.spSourceAxes)f.tri(q(0),q(2),q(1),tex,.03f);else f.tri(q(0),q(1),q(2),tex,.03f);','''const float det=(t.p[1][3]-t.p[0][3])*(t.p[2][4]-t.p[0][4])-(t.p[1][4]-t.p[0][4])*(t.p[2][3]-t.p[0][3]);
   bool tyre=spSourceVerified&&name=="Sprinter"&&t.role==80&&t.wheel>=1&&t.wheel<=4&&!t.lamp&&!t.pad[0]&&!t.pad[1]&&fabsf(det)>=1e-6f&&f.spTyreActive();
   if(spSourceVerified&&f.spSourceAxes)f.tri(q(0),q(2),q(1),tex,.03f,tyre?Frame::SP_TYRE_TAG:-1);else f.tri(q(0),q(1),q(2),tex,.03f);''')
(o/'multifleet.hpp').write_text(s)
