#define main native_historical_entry
#include "native-grove.cpp"
#undef main
int main(int argc,char**argv){
 assert(argc>=3);
 // Exhaustively verify threshold inversion by independent old integer density scan.
 uint64_t thresholdChecks=0;
 for(unsigned r=0;r<=T::Q;r++){unsigned first=UINT32_MAX;
  for(unsigned d=0;d<=30;d++)if(d*T::Q/30>r){first=d;break;}
  assert(SpringAppearance::firstOpenDay(r)==first);thresholdChecks++;
 }
 constexpr size_t n=500000;
 auto g=build(n,45);auto&s=g.leaf;
 auto p=std::make_unique<Park>();auto f=std::make_unique<Frame>(*p,Frame::DistrictProbeTag{});f->resolution(1);f->barkCouponMode=true;f->loadBarkAlbedo(argv[1]);assert(f->loadLeafAtlas(argv[2]));f->useLuminar=true;assert(f->texmatActive());f->useCharacterShadows=false;f->tris.clear();f->tris.shrink_to_fit();
 Stream z(*f);z.groupCull=z.incrementalMode=z.parallelGeometry=z.parallelQuant=z.visibilityEarly=z.reusePose=true;f->foliageOptics=true;
 V eye={0,50,180},look={0,14,0};V wf=(look-eye).normal(),wr=wf.side().normal(),wu=cross(wr,wf).normal();
 float maxX=0,maxY=0;auto measure=[&](V p,float r){V d=p-eye;float depth=d.dot(wf)-r;assert(depth>0);maxX=std::max(maxX,(fabsf(d.dot(wr))+r)/depth);maxY=std::max(maxY,(fabsf(d.dot(wu))+r)/depth);};
 for(size_t i=0;i<s.n();i++)measure(vv(s.pos(i)),s.size[i]*.001f+.30f);
 for(auto& b:s.branch){measure(vv(b.a),b.radius+.15f);measure(vv(b.b),b.tip+.15f);}
 float fit=std::min(.46f/maxX,.43f*f->height/f->width/maxY);
 const auto id=s.id;auto run=[&](const char*label,bool spring,V e,V l,float focal,bool save,int64_t specimen=-1){
  z.springAppearance=spring;z.buildWood(g);
  auto sid=s.checksum(),tid=canonical_checksum(g);
  z.reset(e,l,focal,0,true);z.woodAll(g);z.leavesAll(s,specimen);z.report(label,true,0);if(save&&argc==3)z.save(std::string(label)+".ppm");
  assert(s.id==id&&s.checksum()==sid&&canonical_checksum(g)==tid);
  return std::pair{z.hash(),z.fieldHash};
 };
 // Historical unmodified midsummer state. Actual old/default and candidate RGB + optical hash identical.
 auto summerOld=run("summer-old",false,eye,look,fit,true);
 auto summerPixels=f->image;auto summerDepth=f->depth;
 auto summerNew=run("summer-new",true,eye,look,fit,false);
 assert(summerOld==summerNew&&summerPixels==f->image&&summerDepth==f->depth);std::cout<<"summerDirectRGBExact=1 summerDirectDepthExact=1 pixels="<<summerPixels.size()<<"\n";
 assert(std::all_of(z.visualPhaseQ.begin(),z.visualPhaseQ.end(),[](uint16_t q){return q==T::Q;}));
 auto summerIDsHash=s.checksum();
 // Independent seasonal fixture created at day80 (before all nominal bud days), same canonical stable slot roster.
 std::vector<T::State> base;std::vector<T::Bytes> journals(g.canonical.size());
 for(uint32_t i=0;i<g.canonical.size();i++){
  auto old=g.canonical[i];g.canonical[i]=T::make_tree(old.tree_id,old.seed,old.species,45*T::HOURS_PER_YEAR,80*24);
  base.push_back(g.canonical[i]);refreshDerivedTree(g,i);
 }
 assert(s.id==id&&std::none_of(s.flags.begin(),s.flags.end(),[](uint8_t x){return x&1;}));
 uint64_t replayChecks=0,phaseChecks=0,emergenceChecks=0;std::vector<uint16_t> previous(n,0);
 auto advance=[&](unsigned day){
  for(uint32_t i=0;i<g.canonical.size();i++){
   auto&t=g.canonical[i];T::append(t,journals[i],T::author(t,day*24,T::Op::Advance));
   auto replay=T::replay(base[i],journals[i]);assert(T::snapshot(t)==T::snapshot(replay)&&T::snapshot(t)==T::snapshot(T::rehydrate(T::snapshot(t))));replayChecks+=2;
   refreshDerivedTree(g,i);
  }
  assert(s.id==id);
  z.springAppearance=true;z.buildWood(g);
  uint64_t total=0,young=0,full=0;std::array<uint64_t,6> sp{},spYoung{};float minScale=1;
  for(size_t i=0;i<n;i++){
   const auto&t=g.canonical[s.tree[i]];uint32_t r=T::mix(t.seed^s.id[i])&65535;
   bool canonLiving=r<T::leaf_density(t);assert(bool(s.flags[i]&1)==canonLiving);emergenceChecks++;
   auto q=z.visualPhaseQ[i];assert(q>=SpringAppearance::initialScaleQ&&q>=previous[i]&&q<=T::Q);previous[i]=q;phaseChecks++;
   if(canonLiving){total++;unsigned spec=unsigned(t.species);sp[spec]++;young+=q!=T::Q;full+=q==T::Q;spYoung[spec]+=q!=T::Q;minScale=std::min(minScale,float(q)/T::Q);}
  }
  std::cout<<"day="<<day<<" resident="<<n<<" active="<<total<<" expanding="<<young<<" mature="<<full<<" min_active_scale="<<minScale<<" species=";
  for(unsigned j=0;j<6;j++)std::cout<<sp[j]<<"/"<<spYoung[j]<<",";std::cout<<"\n";
  return std::pair{total,young};
 };
 auto d100=advance(100);assert(d100.first>0&&d100.second==d100.first);
 auto d120=advance(120);assert(d120.first>d100.first&&d120.second>0);
 auto old=run("spring-old",false,eye,look,fit,true),fresh=run("spring-new",true,eye,look,fit,true);auto springPixels=f->image;auto springDepth=f->depth;auto repeat=run("spring-repeat",true,eye,look,fit,false);assert(old.first!=fresh.first&&old.second!=fresh.second&&fresh==repeat&&springPixels==f->image&&springDepth==f->depth);std::cout<<"springDirectRGBExact=1 springDirectDepthExact=1 pixels="<<springPixels.size()<<"\n";
 // Matched macro shows the actual same leaf/branch state, newly grown versus full-size prior rendering.
 size_t specimen=0;while(specimen<n&&(!(s.flags[specimen]&1)||z.visualPhaseQ[specimen]>uint16_t(.68f*T::Q)||s.trees[s.tree[specimen]].species!=2))specimen++;
 assert(specimen<n);V center=vv(s.pos(specimen));V mEye=center+V{.53f,.24f,.58f};
 auto macroOld=run("macro-old",false,mEye,center,.8f,true),macroNew=run("macro-new",true,mEye,center,.8f,true);assert(macroOld.first!=macroNew.first&&macroOld.second!=macroNew.second);
 std::cout<<"macro_id="<<s.id[specimen]<<" scaleQ="<<z.visualPhaseQ[specimen]<<" mature_mm="<<s.size[specimen]<<" actual_m="<<z.visualSize(s,specimen)<<"\n";
 // Isolated same-tick canonical loss/vitality event replay: appearance never revives a canonical lost slot.
 {auto initial=g.canonical[s.tree[specimen]],t=initial;auto q=SpringAppearance::potentialSizeQ(t,s.id[specimen]);T::Bytes journal;
  T::append(t,journal,T::author(t,t.tick,T::Op::LeafLoss,uint16_t(s.id[specimen]>>16),uint16_t(s.id[specimen]),0));
  T::append(t,journal,T::author(t,t.tick,T::Op::Health,0,0,58000));T::append(t,journal,T::author(t,t.tick,T::Op::Water,0,0,61000));
  auto replay=T::replay(initial,journal);assert(T::snapshot(t)==T::snapshot(replay));bool found=false;for(const auto&b:C::branches(t))if(b.branch_index==uint16_t(s.id[specimen]>>16)){found=true;assert(!C::leaf(t,b,uint16_t(s.id[specimen])).living);}
  assert(found&&SpringAppearance::potentialSizeQ(t,s.id[specimen])==q);std::cout<<"sameTickLossVitalityReplayExact=1 lostSlotNotRevived=1 potentialPhaseUnchanged=1\n";}
 auto d145=advance(145);assert(d145.first>=d120.first&&d145.second<d120.second);
 auto d200=advance(200);assert(d200.first==n&&d200.second==0);
 std::cout<<"thresholdChecks="<<thresholdChecks<<" exactCanonicalReplays="<<replayChecks<<" phaseChecks="<<phaseChecks<<" emergenceChecks="<<emergenceChecks<<" historicalSummerRGB="<<summerOld.first<<" historicalSummerField="<<summerOld.second<<" sourceResidentChecksum="<<summerIDsHash<<" finalReplayRoster="<<(s.id==id)<<" maxTrackedCache="<<z.cacheBytes()<<"\n";
 struct rusage ru{};getrusage(RUSAGE_SELF,&ru);std::cout<<"peakRSSBytes="<<uint64_t(ru.ru_maxrss)*1024<<"\n";assert(uint64_t(ru.ru_maxrss)*1024<256000000);
}
