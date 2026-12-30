#define RUGID_WALK_QA 1
#include <render.hpp>
#include <human-render.hpp>
#include "profiles.hpp"
#include "native-sensory.hpp"
#include "climb.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include "collision.hpp"
void Frame::lensBand(int,int){}
double angle(V a,V b){return atan2(cross(a,b).length(),a.dot(b))*180./M_PI;}
int main(int ac,char**av){using namespace climb;using namespace teef_human;assert(load());int who=ac>1?atoi(av[1]):3;int missing=ac>2?atoi(av[2]):-1;int all=ac>3?atoi(av[3]):3;auto pk=std::make_unique<Park>();auto f=std::make_unique<Frame>(*pk,Frame::DistrictProbeTag{});contactAuditOnly=true;std::vector<V> points;taskSurfaceAudit=&points;
 ri::Floor ff=[](double,double){return 0.;};std::function<float(V)> query=[](V){return 0.f;};ri::GroundControl gp;gp.expected=ff;BalanceWalker w(who,who%2,ff,gp,query);Rungs r;r.missing=missing;Controller c(who,r,w.pose());
 long long candidates=0,satN=0,satHit=0;long long vertices=0,held=0,contacts=0,overlap=0,handPen=0,footPen=0,otherPen=0,allPoses=0;double maxPen=0,maxErr=0,maxHandGap=0,maxFootGap=0,maxDrift=0,maxWrist=0,maxPlane=0,maxKnee=0,minKnee=180;V old[3][4]{},last[4]{},normal[3][2]{};int oldfree=-1,penTick=-1,penRig=-1,nearRung=-1;V worstVert{};unsigned worstID=0;auto oldlevels=c.levels();
 for(int t=0;t<1800;t++){if(t&&!c.tick(1./60))break;auto p=c.pose();int free=c.freeLimb();auto levels=c.levels();for(int i=0;i<4;i++)if(i!=free&&i!=oldfree&&t){assert(!memcmp(&p.ladderTarget[i],&last[i],sizeof(V)));held++;}
  for(int l=0;l<all;l++){
   points.clear();f->eye=p.root+V{1,1,l==0?2.f:l==1?18.f:40.f};draw(*f,p,who,true);assert(groundAudit.valid);auto&S=population[who].seg;auto&mesh=population[who].lod[l];assert(points.size()==mesh.v.size());allPoses++;vertices+=points.size();auto&R=resolvedNativePose;V origin=R.pelvis-Y*(.5f*(S[4].a.y+S[25].a.y));const auto&L=turnActualLinks;
   for(int i=0;i<4;i++){
    int j=S[1].a.x<0?1+21*(i%2):22-21*(i%2),b=j+(i>=2?3:0);V actual=origin+L[b+2].at(S[b+2].a),want=p.ladderTarget[i]+ladderCache().data[who][l][i].offset;
    maxErr=std::max(maxErr,double((actual-want).length()));if(t&&i!=free&&i!=oldfree)maxDrift=std::max(maxDrift,double((actual-old[l][i]).length()));old[l][i]=actual;
    V a=L[b].at(S[b].a),m=L[b+1].at(S[b+1].a),e=L[b+2].at(S[b+2].a);
    if(i<2){V n=cross(m-a,e-m).normal();if(t)maxPlane=std::max(maxPlane,angle(n,normal[l][i]));normal[l][i]=n;maxWrist=std::max(maxWrist,angle(e-m,L[b+2].q.apply(S[b+2].b-S[b+2].a)));}
    else{double bend=angle(m-a,e-m);minKnee=std::min(minKnee,bend);maxKnee=std::max(maxKnee,bend);}
    if(i!=free){assert(r.available(levels[i]));double gap=10;
      if(i<2){for(auto id:taskPoseCache().goal[who][l][i].use){auto q=points[id];if(fabsf(q.y-r.y(levels[i]))<=.0181f&&fabsf(q.x)<.31f)gap=std::min(gap,double(fabsf(q.z-(r.z-.035f))));}maxHandGap=std::max(maxHandGap,gap);}
      else{for(auto id:auditShoe[who][l][i%2]){auto q=points[id];if(fabsf(q.z-r.z)<=.0351f&&fabsf(q.x)<.31f)gap=std::min(gap,double(fabsf(q.y-r.y(levels[i])-.018f)));}maxFootGap=std::max(maxFootGap,gap);}contacts++;
    }
   }
   for(auto&tri:mesh.f){auto a=points[tri.i[0]],b=points[tri.i[1]],d=points[tri.i[2]];candidates++;float zl=std::min({a.z,b.z,d.z}),zh=std::max({a.z,b.z,d.z});if(zl>r.z+.036f||zh<r.z-.036f)continue;
     float lo=std::min({a.y,b.y,d.y}),hi=std::max({a.y,b.y,d.y});int from=std::max(0,int(ceilf((lo-.018f-r.first)/r.spacing))),to=std::min(r.count-1,int(floorf((hi+.018f-r.first)/r.spacing)));
     auto test=[&](V c,V dim){satN++;if(taskTriBox(a-c,b-c,d-c,dim-V{.001f,.001f,.001f}))satHit++;};
     for(int k=from;k<=to;k++)if(r.available(k))test({0,r.y(k),r.z},{.31f,.018f,.035f});
     float top=r.y(r.count-1)+.13f;for(float x:{-.31f,.31f})if(std::min({a.x,b.x,d.x})<=x+.021f&&std::max({a.x,b.x,d.x})>=x-.021f)test({x,top*.5f,r.z},{.021f,top*.5f,.037f});
   }
   for(size_t vi=0;vi<points.size();vi++){V v=points[vi];if(fabsf(v.z-r.z)>.038f)continue;int rung=int(std::round((v.y-r.first)/r.spacing));float depth=-100;
    if(r.available(rung))depth=std::min({.31f-fabsf(v.x),.018f-fabsf(v.y-r.y(rung)),.035f-fabsf(v.z-r.z)});
    float rail=std::min({.021f-fabsf(fabsf(v.x)-.31f),v.y,r.y(r.count-1)+.13f-v.y,.037f-fabsf(v.z-r.z)});depth=std::max(depth,rail);
    if(depth>.001f){overlap++;int id=mesh.v[vi].joint[0];if((id>=1&&id<=3)||(id>=7&&id<=21)||(id>=22&&id<=24)||(id>=28&&id<=42))handPen++;else if((id>=4&&id<=6)||(id>=25&&id<=27))footPen++;else otherPen++;if(depth>maxPen){maxPen=depth;penTick=t;penRig=l;nearRung=rung;worstVert=v;worstID=id;}}
   }
  }
  for(int i=0;i<4;i++)last[i]=p.ladderTarget[i];oldfree=free;
  if(c.done||c.blocked)break;
 }
 printf("source triangle candidates %lld SAT tests %lld interiorHit at 1mm %lld\n",candidates,satN,satHit);
 printf("rig %d missing %d done %d blocked %d rejected %d transitions %d skips %d poses %lld sourceVertices %lld heldAnchorPairs %lld heldSourceContacts %lld maxEndpointResidual %.9g maxHeldDrift %.9g maxHandGap %.9g maxSoleGap %.9g maxWristBend %.5f peakElbowPlaneStep %.5f kneeFlex %.5f %.5f vertexOverlapOver1mm %lld arm %lld leg %lld other %lld maxPen %.6f worst tick %d lod %d rung %d joint %u v=(%.6f %.6f %.6f)\n",who,missing,c.done,c.blocked,c.rejected,c.transitions,c.skips,allPoses,vertices,held,contacts,maxErr,maxDrift,maxHandGap,maxFootGap,maxWrist,maxPlane,minKnee,maxKnee,overlap,handPen,footPen,otherPen,maxPen,penTick,penRig,nearRung,worstID,worstVert.x,worstVert.y,worstVert.z);
}
