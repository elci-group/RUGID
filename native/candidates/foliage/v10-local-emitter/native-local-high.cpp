#define main native_historical_entry
#include "native-grove.cpp"
#undef main
static uint64_t sum(const std::array<uint64_t,256>& a){return std::accumulate(a.begin(),a.end(),uint64_t(0));}
int main(int argc,char**argv){
 assert(argc>=3);
 // Independent geometric calibration: exact solid-angle sum and all edge-tap angular mappings.
 double omega=0;for(unsigned x=0;x<LocalCubeField::N;x++)for(unsigned y=0;y<LocalCubeField::N;y++)omega+=LocalCubeField::cellOmega(x,y);
 assert(std::abs(6*omega-4*3.14159265358979323846)<1e-11);
 uint64_t edgeChecks=0;
 for(unsigned face=0;face<6;face++)for(int e=0;e<4;e++)for(int i=0;i<int(LocalCubeField::N);i++){
  int x=e==0?-1:e==1?LocalCubeField::N:i,y=e==2?-1:e==3?LocalCubeField::N:i;
  auto a=LocalCubeField::tap({face,0,0},x,y);assert(a.face!=face);
  V expected=LocalCubeField::ray(face,2*(x+.5f)/LocalCubeField::N-1,2*(y+.5f)/LocalCubeField::N-1).normal();
  V actual=LocalCubeField::ray(a.face,2*(a.x+.5f)/LocalCubeField::N-1,2*(a.y+.5f)/LocalCubeField::N-1).normal();
  assert(expected.dot(actual)>.999f);edgeChecks++;
 }
 std::cout<<"cubeSolidAngle="<<std::setprecision(15)<<6*omega<<" edgeRemapChecks="<<edgeChecks<<"\n";
 {LocalCubeField a,b;V src{0,8,0};
  a.init(src,18);b.init({4,8,0},18);
  auto block=src+V{2,-2,0};a.guard(block,.2f);a.splat(block,.03f,.83f,true);a.finish();
  b.finish();
  float before=a.query(src+V{1,-1,0}),behind=a.query(src+V{4,-4,0}),seamA=a.query(src+V{4,-4.001f,0}),seamB=a.query(src+V{4.001f,-4,0}),other=a.query(src+V{0,-4,4});
  assert(before==1&&behind<.96f&&other==1&&std::abs(seamA-seamB)<.05f);
  assert(a.query(src+V{0,1,0})==0&&a.query(src+V{0,-9,0})==0&&a.query(src+V{19,-1,0})==0);
  assert(b.query(src+V{4,-4,0})==1);
  bool bad=false;try{a.guard(src,.1f);}catch(const std::range_error&){bad=true;}assert(bad);
  bad=false;try{a.init(src,25);}catch(const std::range_error&){bad=true;}assert(bad);
  std::cout<<"blockerBefore="<<before<<" blockerBehind="<<behind<<" seamA="<<seamA<<" seamB="<<seamB<<" offRay="<<other<<" secondEmitter="<<b.query(src+V{4,-4,0})<<" sourcePlaneDomainRefusal=1 casterGuard=1 invalidRadius=1 syntheticSeamTaps="<<a.seamTaps<<"\n";
 }
 auto g=build(500000,45);auto&s=g.leaf;const auto csum=s.checksum(),tsum=canonical_checksum(g);
 auto p=std::make_unique<Park>();auto f=std::make_unique<Frame>(*p,Frame::DistrictProbeTag{});f->resolution(1);f->barkCouponMode=true;f->loadBarkAlbedo(argv[1]);assert(f->loadLeafAtlas(argv[2]));f->useLuminar=true;assert(f->texmatActive());f->useCharacterShadows=false;f->tris.clear();f->tris.shrink_to_fit();Stream z(*f);z.groupCull=z.incrementalMode=z.parallelGeometry=z.parallelQuant=z.visibilityEarly=z.reusePose=true;f->foliageOptics=true;z.buildWood(g);
 V wideEye={0,50,180},wideLook={0,14,0};V wf=(wideLook-wideEye).normal(),wr=wf.side().normal(),wu=cross(wr,wf).normal();
 float maxX=0,maxY=0;auto measure=[&](V p,float r){V d=p-wideEye;float depth=d.dot(wf)-r;assert(depth>0);maxX=std::max(maxX,(fabsf(d.dot(wr))+r)/depth);maxY=std::max(maxY,(fabsf(d.dot(wu))+r)/depth);};
 for(size_t i=0;i<s.n();i++)measure(vv(s.pos(i)),s.size[i]*.001f+.30f);
 for(auto& b:s.branch){measure(vv(b.a),b.radius+.15f);measure(vv(b.b),b.tip+.15f);}
 float fit=std::min(.46f/maxX,.43f*f->height/f->width/maxY);
 auto run=[&](const char*label,V eye,V look,float focal,uint32_t tick,bool shadow,bool save){
  f->localShadows=shadow;z.reset(eye,look,focal,tick,true);z.woodAll(g);z.leavesAll(s);z.report(label,true,0);
  if(save)z.save(std::string(label)+".ppm");
  assert(s.checksum()==csum&&canonical_checksum(g)==tsum);
  if(f->localEmitters){
   assert(f->localFields.size()==f->regionalLights.size());
   for(size_t j=0;j<f->localFields.size();j++){auto& a=f->localFields[j];assert(a.ready&&a.leaves>0&&a.wood>0&&a.above>0&&a.outside>0&&a.depositQ>0&&sum(f->localQueries[j])>0);
    std::cout<<label<<" emitter="<<j<<" hash="<<a.hash()<<" leaves="<<a.leaves<<" wood="<<a.wood<<" above="<<a.above<<" outside="<<a.outside<<" seamTaps="<<a.seamTaps<<" depositQ="<<a.depositQ<<" storedQ="<<a.storedQ<<" saturation="<<a.saturation<<" queries="<<sum(f->localQueries[j])<<" attenuated="<<sum(f->localAttenuated[j])<<" unsupported="<<sum(f->localUnsupported[j])<<" bytes="<<a.bytes()<<"\n";
   }
  }
  return z.hash();
 };
 auto legacy=run("legacy",wideEye,wideLook,fit,0,false,true);
 assert(legacy==3970566914110882843ull);
 std::vector<teef_luminar::Projection> lamps{{{-30,16,-28},19},{{-18,15,-27},19}};
 V lo{1e30f,1e30f,1e30f},hi{-1e30f,-1e30f,-1e30f};for(size_t i=0;i<s.n();i++)Stream::extend(lo,hi,vv(s.pos(i)),0);
 for(auto&b:s.branch){Stream::extend(lo,hi,vv(b.a),b.radius);Stream::extend(lo,hi,vv(b.b),b.tip);}
 assert(lamps[0].source.y>lo.y&&lamps[0].source.y<hi.y);
 bool failedOld=false;try{OpticalField bad;bad.init(lamps[0].source,lo,hi);}catch(const std::range_error&){failedOld=true;}assert(failedOld);
 std::cout<<"actualSourcePlaneStraddleOldRefusal="<<failedOld<<" minY="<<lo.y<<" maxY="<<hi.y<<" sourceY="<<lamps[0].source.y<<"\n";
 z.setLocalEmitters(lamps);
 V e{-18,15,-2},l{-25,11,-27};
 auto off=run("local-off",e,l,.72f,5,false,true);auto offDepth=f->depth;
 auto on=run("local-on",e,l,.72f,5,true,true);auto pix=f->image;assert(off!=on&&offDepth==f->depth);
 auto a0=f->localFields[0].hash(),a1=f->localFields[1].hash();assert(a0!=a1&&sum(f->localAttenuated[0])&&sum(f->localAttenuated[1]));
 auto repeat=run("local-repeat",e,l,.72f,5,true,false);assert(repeat==on&&pix==f->image&&offDepth==f->depth);
 auto near=run("local-close",V{-24,15,-10},V{-24,11,-27},.85f,5,true,true);assert(near!=on);
 // Changing only one source invalidates its field; the other rebuilt source MUST be exact.
 lamps[1].source.x+=.5f;z.setLocalEmitters(lamps);auto moved=run("local-moved",e,l,.72f,5,true,false);assert(f->localFields[0].hash()==a0&&f->localFields[1].hash()!=a1&&moved!=on);
 // Wind tick changes source-local optical field with unchanged canonical state.
 auto b1=f->localFields[1].hash();auto wind=run("local-wind",e,l,.72f,14,true,false);assert(f->localFields[1].hash()!=b1&&wind!=moved);
 auto finalCache=z.cacheBytes();
 // Revert to exact original default, including actual raw RGB hash.
 z.setLocalEmitters({});auto back=run("legacy-return",wideEye,wideLook,fit,0,false,false);assert(back==legacy);
 struct rusage ru{};getrusage(RUSAGE_SELF,&ru);
 std::cout<<"localDirectRepeatRGBDepthExact=1 matchedShadowDepthExact=1 sourceIndependentRebuildExact=1 windDynamic=1 legacyOptOutExact=1 stableIDsCanonicalExact=1 trackedLocalBytes="<<finalCache<<" peakRSSBytes="<<uint64_t(ru.ru_maxrss)*1024<<"\n";
 assert(uint64_t(ru.ru_maxrss)*1024<256000000);
}
