import pathlib,sys
p=pathlib.Path(sys.argv[1]);o=pathlib.Path(sys.argv[2])
def rep(s,a,b):
 assert s.count(a)==1,(a,s.count(a));return s.replace(a,b)
s=(p/'native/adapter/render-piccadilly.hpp').read_text()
s=rep(s,'struct Frame{','''#include "cover-normal.hpp"
struct Frame{
 a2cover::Atlas a2CoverAtlas;bool a2Cover=false; static constexpr int A2_COVER_TAG=-15015;
 std::vector<uint8_t> a2CoverMask;std::array<uint64_t,1440> a2CoverSamples{};
 bool enableA2Cover(bool on,const char*path=nullptr){a2Cover=on&&a2CoverAtlas.load(path);return a2Cover;}
 bool a2CoverActive()const{return a2Cover&&useLuminar&&texmatActive()&&a2CoverAtlas.valid();}
 V finishA2Cover(V rgb0,const TexMatTerms&t,float u,float v,float footprint,int band){
   if(!std::isfinite(u)||!std::isfinite(v)||!std::isfinite(footprint))return rgb0;
   float q[3];a2CoverAtlas.sample(u,v,footprint,q);V n{q[0],q[1],q[2]};constexpr float rough=.6f;
   float delta=clamp(n.dot(t.incident))-clamp(t.incident.z);
   float wide=sq(sq(clamp(n.dot(t.halfway)))),flat=sq(sq(clamp(t.halfway.z)));
   float shiny=mix(sq(sq(wide))-sq(sq(flat)),wide-flat,rough);
   float reflect=clamp(max(rgb0.x,max(rgb0.y,rgb0.z))/150.f,0.f,1.f);
   ++texmatShaded[band];++a2CoverSamples[band];
   return rgb0*(1.f+delta*(.29f+.70f*t.direct))+V{1.f,.90f,.73f}*(shiny*(1.f-rough)*reflect*t.direct*(10.f+11.f*wet));
 }
''')
s=rep(s,'if(!paintVisible.empty())paintVisible[i]=0;','if(!paintVisible.empty())paintVisible[i]=0;\n       if(!a2CoverMask.empty())a2CoverMask[i]=0;')
s=rep(s,'rgb0=finishDieselTexmat(rgb0,t.material,78+t.tex-CAR_FIRST,u,v,footprint,lo/lines);++carMaterialPixels[lo/lines];','''if(t.dltPatch==A2_COVER_TAG&&t.tex==CAR_FIRST+3&&a2CoverActive()){
         float fp=max(hypotf(640.f*ux,480.f*vx),hypotf(640.f*uy,480.f*vy));rgb0=finishA2Cover(rgb0,t.material,u,v,fp,lo/lines);if(!a2CoverMask.empty())a2CoverMask[i]=1;
        }else rgb0=finishDieselTexmat(rgb0,t.material,78+t.tex-CAR_FIRST,u,v,footprint,lo/lines);
        ++carMaterialPixels[lo/lines];''')
(o/'render-piccadilly.hpp').write_text(s)
s=(p/'native/adapter/multifleet.hpp').read_text()
s=rep(s,'f.tri(q(0),q(1),q(2),tex,.03f);','''const float det=(t.p[1][3]-t.p[0][3])*(t.p[2][4]-t.p[0][4])-(t.p[1][4]-t.p[0][4])*(t.p[2][3]-t.p[0][3]);
   bool cover=a2SourceVerified&&name=="AudiA2"&&t.role==81&&t.wheel>=1&&t.wheel<=4&&!t.lamp&&!t.pad[0]&&t.pad[1]==15&&fabsf(det)>=1e-6f&&f.a2CoverActive();
   f.tri(q(0),q(1),q(2),tex,.03f,cover?Frame::A2_COVER_TAG:-1);''')
(o/'multifleet.hpp').write_text(s)
