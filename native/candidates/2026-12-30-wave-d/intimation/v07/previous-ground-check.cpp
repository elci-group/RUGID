#define RUGID_WALK_QA 1
#include <render.hpp>
#include <human-render.hpp>
#include "profiles.hpp"
#include "native-adapter.hpp"
#include "fixtures.hpp"
#include <cassert>
#include <cstdio>
#include <numeric>
void Frame::lensBand(int,int){}
struct Acc {double min=1e6,rms=0,err=0,minLoad=1e6,peakAdjust=0,gap=0,maxBodyRate=0,oldGap=0,heelload=0,toeload=0,heelCOP=0,toeCOP=0,maxSupportHeight=0,maxLoadedGap=0,maxShoeTick=0,maxMatched=0,maxContactCellResidual=0;unsigned long long frames=0,verts=0,forceCells=0,pairs=0,baseBelow=0,below=0,invalid=0,held=0,heelN=0,toeN=0,observed=0,response=0,late=0,planned=0,loaded=0,sameContact=0;};
int main(int argc,char**argv){
 int fixture=argc>1?atoi(argv[1]):-1,lod=argc>2?atoi(argv[2]):0;
 assert(teef_human::load());auto park=std::make_unique<Park>();auto F=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});teef_human::contactAuditOnly=true;
 for(int kind=0;kind<4;kind++){if(fixture>=0&&kind!=fixture)continue;Acc a{};
 for(unsigned who=0;who<10;who++){
  GroundFixture field{kind};ri::Floor ground=[&](double x,double z){return field.h(x,z);};std::function<float(V)> actual=[&](V p){return float(ground(p.x,p.z));};
  ri::GroundControl c;c.expected=[&](double x,double z){return kind==3?0:ground(x,z);};
  GroundWalker walker(who,who%2,ground,c,actual,735.,false);
  std::array<std::vector<V>,2> previous{};std::array<size_t,2> lowIndex{};
  int injected=-1,start=-1;ri::P plan{};double hd=0;uint64_t firstStep=0;
  for(int t=0;t<240;t++){
   auto last=walker.sample().state;double yaw=t<115?0:std::min(.65,(t-115)*.012);
   ri::P cmd=t<12||t>215?ri::P{}:ri::P{1.15*sin(yaw),0,1.15*cos(yaw)};
   auto&sample=walker.step({cmd},1./60.);const auto&st=sample.state;
   if(kind==3&&sample.planned&&start<0&&st.swing>=0){start=t;plan=st.end;hd=st.headingEnd;firstStep=st.steps;}
   if(kind==3&&injected<0&&start>=0&&t>=start+3&&st.swing>=0&&st.steps==firstStep){field.active=true;field.centre=plan+ri::rotate({.008,0,.04},hd);field.yaw=hd;injected=t;}
   auto base=ordinaryPose(sample,who,who%2);F->eye=base.root+V{1,1,lod==0?2.f:lod==1?20.f:45.f};
   // Measure the actual 0.5 mesh on the same accepted trajectory and query.
   auto priorAudit=teef_human::walkAudit;teef_human::draw(*F,base,who,true);teef_human::walkAudit=priorAudit;for(auto&foot:teef_human::emittedShoe){double min=1e6;for(auto v:foot)min=std::min(min,double(v.y-actual(v)));if(min<-.00001)a.baseBelow++;a.oldGap=std::min(a.oldGap,min);}
   auto pose=walker.pose();teef_human::draw(*F,pose,who,true);auto&r=teef_human::groundAudit;
   if(!r.valid){++a.invalid;fprintf(stderr,"invalid kind=%d actor=%u t=%d rejected=%llu\n",kind,who,t,(unsigned long long)walker.rejected);continue;}
   a.frames++;a.err=std::max(a.err,std::abs(r.total-735.));
   if(st.detected)a.observed++;if(st.response)a.response++;
   for(int k=0;k<2;k++){
    if(last.feet[k].planted&&st.feet[k].planted){assert((last.feet[k].p-st.feet[k].p).len()==0&&last.feet[k].heading==st.feet[k].heading);a.pairs++;}
    auto&shoe=teef_human::emittedShoe[k];auto&cells=r.cells[k];a.verts+=shoe.size();
    double min=1e6;size_t low=0;for(size_t j=0;j<shoe.size();j++){double h=shoe[j].y-actual(shoe[j]);if(h<min){min=h;low=j;}}
    if(previous[k].size()==shoe.size()){for(size_t j=0;j<shoe.size();j++)a.maxShoeTick=std::max(a.maxShoeTick,double((shoe[j]-previous[k][j]).length()));
      if(last.feet[k].planted&&st.feet[k].planted&&shoe[lowIndex[k]].y-actual(shoe[lowIndex[k]])<min+.0005){auto d=shoe[lowIndex[k]]-previous[k][lowIndex[k]];a.maxMatched=std::max(a.maxMatched,double(d.length()));a.sameContact++;}
    }
    previous[k]=shoe;lowIndex[k]=low;
    if(st.feet[k].planted){double closest=min;for(const auto&c:cells)closest=std::min(closest,double(c.gap));a.maxContactCellResidual=std::max(a.maxContactCellResidual,std::abs(closest));}a.min=std::min(a.min,min);
    if(min<-.00001)++a.below;if(st.feet[k].planted){a.gap=std::max(a.gap,min);a.rms+=min*min;a.maxSupportHeight=std::max(a.maxSupportHeight,r.minGap[k]);}
    if(!st.feet[k].planted)assert(r.vertical[k]==0);
    double sum=0;double cop=0;for(auto cell:cells){assert(cell.area>0&&cell.vertical>=0&&std::isfinite(cell.vertical)&&cell.gap>-.00001);if(cell.vertical>1e-8){a.loaded++;a.maxLoadedGap=std::max(a.maxLoadedGap,double(cell.gap));}sum+=cell.vertical;cop+=cell.vertical*cell.v;a.forceCells++;a.minLoad=std::min(a.minLoad,cell.vertical);}
    assert(std::abs(sum-r.vertical[k])<1e-7);assert(std::abs(r.vertical[k]-735*pose.supportShare[k])<1e-6);
    assert(r.vertical[k]<1e-7||std::abs(cop/sum-r.cop[k])<2e-7);
    a.peakAdjust=std::max(a.peakAdjust,std::abs(r.heightAdjustment[k]));
    double ph=ri::phaseOf(st)-k*.5;ph-=floor(ph);if(st.motionWeight>.8&&r.vertical[k]>735*.10){
      if(ph<.095){a.heelCOP+=r.cop[k];a.heelN++;}
      if(ph>.49&&ph<.59){a.toeCOP+=r.cop[k];a.toeN++;}
    }
   }
   a.maxBodyRate=std::max(a.maxBodyRate,(st.root-last.root).flat()*60);
  }
  a.held+=walker.rejected;a.late+=walker.sample().state.lateDefer;a.planned+=walker.sample().state.plannedShifts;
  fprintf(stderr,"actor=%u kind=%d steps=%llu reject=%llu reason=%u lod=%u\n",who,kind,(unsigned long long)walker.sample().state.steps,(unsigned long long)walker.rejected,walker.lastError,walker.lastLOD);assert(walker.sample().state.steps>3);
 }
 auto&w=teef_human::walkAudit;
 printf("kind=%d lod=%d frames=%llu sourceVertices=%llu forceCells=%llu stancePairs=%llu baseBelow=%llu baseMin=%.9g below10um=%llu min=%.9g maxPlantedGap=%.9g bodyWeightError=%.9g heelCOP=%.6g toeCOP=%.6g heelN=%llu toeN=%llu maxHeightAdjust=%.6g invalid=%llu rejected=%llu observed=%llu response=%llu late=%llu planned=%llu lengths=%llu lenErr=%.9g ankleErr=%.9g nonfinite=%llu loadedCells=%llu maxLoadedGap=%.9g maxShoeTick=%.9g maxMatchedTread=%.9g matchedTread=%llu maxCombinedPlantedClearance=%.9g\n",kind,lod,a.frames,a.verts,a.forceCells,a.pairs,a.baseBelow,a.oldGap,a.below,a.min,a.gap,a.err,a.heelCOP/a.heelN,a.toeCOP/a.toeN,a.heelN,a.toeN,a.peakAdjust,a.invalid,a.held,a.observed,a.response,a.late,a.planned,(unsigned long long)w.lengthChecks,w.maxLengthError,w.maxFootError,(unsigned long long)w.nonfinite,a.loaded,a.maxLoadedGap,a.maxShoeTick,a.maxMatched,a.sameContact,a.maxContactCellResidual);
 fflush(stdout);assert(a.frames==2400&&a.invalid==0&&a.below==0&&a.err<1e-5&&a.heelN&&a.toeN&&a.toeCOP/a.toeN>a.heelCOP/a.heelN+.20&&w.nonfinite==0&&w.maxLengthError<6e-6&&w.maxFootError<2e-5);
 teef_human::walkAudit={};
 }
}
