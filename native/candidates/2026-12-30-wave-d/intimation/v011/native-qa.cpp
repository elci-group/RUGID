#define RUGID_WALK_QA 1
#include <render.hpp>
#include <human-render.hpp>
#include "profiles.hpp"
#include "native-sensory.hpp"
#include "work-task.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include "collision.hpp"
void Frame::lensBand(int,int){}
double dmax(double a,double b){return std::max(a,b);}
bool bitV(V a,V b){return !memcmp(&a,&b,sizeof(V));}
struct M{int n=0,contact=0,nearFaces=0,tips=0,tableN=0,boxN=0,actualHand=0,reject=0;long long sole=0,leg=0;
 double gap=0,penetration=0,table=0,minSole=100,maxLeg=0,maxBone=0,freeHandSpeed=0,peakEntry=0,lockedY=0,planeSupport=0,digitSpan=0,neckChange=0,thorax=0,handDiff=0,seam=0;
};
struct Sample{std::array<V,6> ends;std::array<std::vector<V>,2> shoes;};
int main(int argc,char**argv){using namespace work011;using namespace teef_human;assert(load());auto park=std::make_unique<Park>();auto f=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});contactAuditOnly=true;int lod=argc>1?atoi(argv[1]):0;int all=argc>2?atoi(argv[2]):10;int stride=argc>3?atoi(argv[3]):4;
 TaskBoxScan colBox,colTop,colApron,colLeg;bool tri=argc>4;M m;int cx[10]={},tx[10]={};double tp[10]={},bp[10]={},ma[10]={},allTable[10]{},allBox[10]{},allApron=0,allLeg=0;uint64_t allVertices=0,allBoxN=0,allTableN=0;std::vector<V> actual;taskSurfaceAudit=&actual;
 for(int who=0;who<all;who++)for(int mir=0;mir<2;mir++){
  auto&P=population[who];auto&S=P.seg;auto&mesh=P.lod[lod];
  ri::Floor ff=[=](double x,double z){return mir?.016*x+.021*z:0.;};std::function<float(V)> field=[&](V p){return float(ff(p.x,p.z));};ri::GroundControl gp;gp.expected=ff;BalanceWalker w(who,who%2,ff,gp,field);for(int i=0;i<30;i++)w.step({},1./60.);
  auto base=w.pose();auto st=fixture(base,who,mir);Task t(who,st,base);f->eye=base.root+V{1,1,lod==0?2.f:lod==1?18.f:40.f};draw(*f,base,who,true);assert(groundAudit.valid);
  Sample baseline;for(int k=0;k<2;k++){auto q=kneeActual[k];baseline.ends[3*k]=q.a;baseline.ends[3*k+1]=q.m;baseline.ends[3*k+2]=q.e;baseline.shoes[k]=emittedShoe[k];}
  std::vector<unsigned> handIDs[2];for(int si=0;si<2;si++){int j=1+21*si,k=S[j].a.x<0?0:1;for(unsigned i=0;i<mesh.v.size();i++){bool flag=true;auto&v=mesh.v[i];for(int q=0;q<4&&v.weight[q];q++){int id=v.joint[q];flag&=(id==j+2||(id>=j+6&&id<=j+20));}if(flag)handIDs[k].push_back(i);}assert(!handIDs[k].empty());}
  V older[2]{};float minOff=100,maxOff=-100,oldBoxY=0;
  for(int tick=0;tick<480;tick++){auto ev=tick==30?Event::Take:tick==210?Event::Place:Event::Tick;bool ok=t.step(ev,1./60.,base);if(!ok){printf("REJECT who%d mirror%d tick%d stage%d\n",who,mir,tick,int(t.state().stage));assert(ok);}
   if(tick%stride)continue;auto p=t.pose();int stage=int(t.state().stage);auto&stt=t.state();actual.clear();draw(*f,p,who,true);assert(groundAudit.valid);m.n++;
   assert(actual.size()==mesh.v.size());
   if(tri){V tc=(st.start+st.dest)*.5f-Y*(st.half.y+.022f);auto check=[&](TaskBoxScan& b,V c,V size){b.test(actual,mesh,c,st.right,st.forward,size);};auto old=colBox.worstDepth;check(colBox,p.workCentre,st.half);if(colBox.worstDepth>old){auto&face=mesh.f[colBox.worstFace];fprintf(stderr,"SAT depth %.8f who%d l%d tick%d stage%d face%u mat%s origin (%u %u %u)\n",colBox.worstDepth,who,lod,tick,stage,colBox.worstFace,P.mats[face.mat].name.c_str(),mesh.v[face.i[0]].joint[0],mesh.v[face.i[1]].joint[0],mesh.v[face.i[2]].joint[0]);}check(colTop,tc,{.47f,.022f,.155f});check(colApron,tc-Y*.053f,{.425f,.025f,.1f});float hh=(tc.y-.022f)*.5f;for(float x:{-.405f,.405f})for(float z:{-.10f,.10f})check(colLeg,tc+st.right*x+st.forward*z-Y*(hh+.022f),{.019f,hh,.019f});}for(auto a:actual){allVertices++;V d=a-p.workCentre;float hit=std::min({st.half.x-fabsf(d.dot(st.right)),st.half.y-fabsf(d.y),st.half.z-fabsf(d.dot(st.forward))});allBox[stage]=dmax(allBox[stage],hit);allBoxN+=hit>1.e-5f;
    V t=a-((st.start+st.dest)*.5f-Y*(st.half.y+.022f));float xx=t.dot(st.right),yy=t.y,zz=t.dot(st.forward);float layer=std::min({.47f-fabsf(xx),.022f-fabsf(yy),.155f-fabsf(zz)});allTable[stage]=dmax(allTable[stage],layer);allTableN+=layer>1.e-5f;
    float apron=std::min({.425f-fabsf(xx),.025f-fabsf(yy+.053f),.1f-fabsf(zz)});allApron=dmax(allApron,apron);
    float halfH=(st.start.y-st.half.y-.044f)*.5f;float leg=std::min({.019f-fabsf(fabsf(xx)-.405f),.019f-fabsf(fabsf(zz)-.10f),halfH-fabsf(yy+halfH+.022f)});allLeg=dmax(allLeg,leg);
   }
   float hip=.5f*(S[4].a.y+S[25].a.y);auto&R=resolvedNativePose;V origin=R.pelvis-R.up*hip;auto world=[&](V v){return origin+R.right*v.x+R.up*v.y+R.forward*v.z;};
   if(stage<=2)assert(bitV(p.workCentre,st.start));if(stage>=7)assert(bitV(p.workCentre,st.dest));
   if(tick>0&&p.workCentre.y>oldBoxY+.00001f)assert(stt.latched[0]&&stt.latched[1]);oldBoxY=p.workCentre.y;
   m.handDiff=dmax(m.handDiff,fabs(p.workAim[0]-p.workAim[1]));m.thorax=dmax(m.thorax,fabs(p.workPitch*.51f));m.seam=dmax(m.seam,fabs(p.workAdvance[0]-p.workAdvance[1]));
   const double bench=st.parcelKg*9.81*(1-p.workLoadFraction);
   const double loadErr=fabs(groundAudit.total+bench-735-st.parcelKg*9.81);assert(loadErr<1.e-5);m.planeSupport=dmax(m.planeSupport,loadErr);
   if(t.state().stage==Stage::Hold)assert(p.workLoadFraction==1.&&bench==0.);if(t.state().stage==Stage::Done)assert(p.workLoadFraction==0.);
   for(int k=0;k<2;k++){
    auto K=kneeActual[k];for(auto [a,b]:{std::pair<V,V>{K.a,baseline.ends[k*3]},std::pair<V,V>{K.m,baseline.ends[k*3+1]},std::pair<V,V>{K.e,baseline.ends[k*3+2]}}){m.leg++;m.maxLeg=dmax(m.maxLeg,(a-b).length());assert(bitV(a,b));}
    assert(baseline.shoes[k].size()==emittedShoe[k].size());for(size_t i=0;i<emittedShoe[k].size();i++){V a=emittedShoe[k][i];assert(bitV(baseline.shoes[k][i],a));m.sole++;m.minSole=std::min(m.minSole,double(a.y-field(a)));}
    int j=S[1].a.x<0?(1+21*k):(22-21*k);auto&L=turnActualLinks;V sh=world(L[j].at(S[j].a)),el=world(L[j+1].at(S[j+1].a)),wr=world(L[j+2].at(S[j+2].a));
    m.maxBone=dmax(m.maxBone,fabs((sh-el).length()-(S[j].a-S[j+1].a).length()));m.maxBone=dmax(m.maxBone,fabs((wr-el).length()-(S[j+2].a-S[j+1].a).length()));
    if(tick) m.freeHandSpeed=dmax(m.freeHandSpeed,(wr-older[k]).length()*60/stride);older[k]=wr;
    double minSide=100,nearDist=100;int nearCount=0;for(unsigned i:handIDs[k]){auto&v=mesh.v[i];V local{};for(int z=0;z<4&&v.weight[z];z++) local=local+L[v.joint[z]].at(v.p)*(v.weight[z]/255.f);V a=world(local),d=a-p.workCentre;
     float x=d.dot(st.right),y=d.y,z=d.dot(st.forward);float in=std::min({st.half.x-fabsf(x),st.half.y-fabsf(y),st.half.z-fabsf(z)});
     if(in>.00001f){m.boxN++;cx[stage]++;bp[stage]=dmax(bp[stage],in);}m.penetration=dmax(m.penetration,in);
     float side=(k?1:-1)*x-st.half.x; if(fabsf(y)<=st.half.y&&fabsf(z)<=st.half.z){minSide=std::min(minSide,double(side)); nearCount+=fabsf(side)<.004f;}
     float y0=st.start.y-st.half.y,down=y0-a.y;V td=a-(st.start+st.dest)*.5f;float inside=std::min({.47f-fabsf(td.dot(st.right)),.155f-fabsf(td.dot(st.forward)),down,.044f-down});
     if(inside>.00002f){m.tableN++;tx[stage]++;tp[stage]=dmax(tp[stage],inside);}m.table=dmax(m.table,inside);
     m.actualHand++;
    }
    if(p.workAim[k]>.99999f){m.contact++;m.gap=dmax(m.gap,fabs(minSide));ma[who]=dmax(ma[who],fabs(minSide));m.nearFaces+=nearCount>0;minOff=std::min(minOff,float(minSide));maxOff=std::max(maxOff,float(minSide));}
   }
  }
  assert(!t.rejected&&t.state().stage==Stage::Done);
 }
 printf("lod %d rigs %d mirror+gentleGrade 2 ticks/%d poses %d lowerEndpointsBitwise %lld shoePointsBitwise %lld armLengthError %.9g skinVerticesChecked %d contactSamples %d contactWithin4mm %d maxAbsContactGap %.9g maxBoxInside %.9g boxOverlapVerts %d maxTableInside %.9g tableOverlapVerts %d minSole %.9g loadError %.9g maxWristSpeed %.9g displayAimDelta %.6f thoraxIndependentRad %.6f shoulderAdvanceDiff %.6f\n",
 lod,all,stride,m.n,m.leg,m.sole,m.maxBone,m.actualHand,m.contact,m.nearFaces,m.gap,m.penetration,m.boxN,m.table,m.tableN,m.minSole,m.planeSupport,m.freeHandSpeed,m.handDiff,m.thorax,m.seam);
 printf("all mesh vertices %llu boxN %llu tableN %llu apronDepth %.7g benchLegDepth %.7g\n",(unsigned long long)allVertices,(unsigned long long)allBoxN,(unsigned long long)allTableN,allApron,allLeg);
 if(tri)for(auto [nm,b]:{std::pair<const char*,TaskBoxScan*>{"parcel",&colBox},{"top",&colTop},{"apron",&colApron},{"four legs",&colLeg}})printf("triangle SAT %s total %llu narrow %llu interiorHit %llu at %.9f m inward margin; max inscribed crossing depth %.9f\n",nm,(unsigned long long)b->total,(unsigned long long)b->narrow,(unsigned long long)b->hit,b->margin,b->worstDepth);
 for(int i=0;i<10;i++)printf("geometryStage %d parcel %.8f table %.8f\n",i,allBox[i],allTable[i]);
 for(int i=0;i<10;i++)printf("stage %s tableN%d %.7f boxN%d %.7f ; rig%d worstFaceGap %.7f\n",name(Stage(i)),tx[i],tp[i],cx[i],bp[i],i,ma[i]);
 assert(m.n==all*2*((480+stride-1)/stride)&&m.nearFaces==m.contact&&m.gap<.0001&&m.maxBone<.000002&&m.minSole>-.00001);
 assert(allBoxN==0&&allTableN==0&&allApron<.00001&&allLeg<.00001&&m.boxN==0&&m.tableN==0);
 if(tri)assert(colBox.total&&colTop.total&&colApron.total&&colLeg.total&&!colBox.hit&&!colTop.hit&&!colApron.hit&&!colLeg.hit);

}
