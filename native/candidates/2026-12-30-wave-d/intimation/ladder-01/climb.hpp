#pragma once
// Goal-state solver. The only caller goal is a minimum rung index for both
// feet. No temporal stage script; free-limb and body advances are picked from
// current contacts and source reach. Three contacts remain fixed in a swing.
namespace climb {
struct Rungs{float z=.40f,spacing=.235f,first=.20f;int missing=-1;int count=15,goalFoot=6;
 bool available(int r)const{return r>=0&&r<count&&r!=missing;}
 float y(int r)const{return first+spacing*r;}
};
class Controller{
 unsigned who_;Rungs ladder_;teef_char::BodyPose base_{};float legLength_,height_,hip_;
 std::array<int,4> level_{},next_{};V initial_[4]{},final_[4]{};float startPelvis_=0,targetPelvis_=0,u_=0,duration_=0;int moving_=-1;
 teef_char::BodyPose current_{};
 V anchor(int i,int r)const {auto&S=teef_human::population[who_].seg;int j=S[1].a.x<0?1+21*(i%2):22-21*(i%2);
  return {i<2?S[j].a.x:S[j+5].a.x*.80f,ladder_.y(r),ladder_.z};}
 bool valid(teef_char::BodyPose p)const{for(int l=0;l<3;l++){auto q=p;if(!teef_human::ladderFit(q,who_,l))return false;}return true;}
 teef_char::BodyPose make(float dy,const V*a)const{auto p=base_;p.pelvis={0,dy,-.107f};p.root={0,dy-hip_,-.107f};p.chest=p.pelvis+Y*.33f;p.neck=p.root+Y*p.headPivotY;p.headPitch=-.10f;p.headYaw=0;
  for(int i=0;i<4;i++)p.ladderTarget[i]=a[i];return p;}
 static V transit(int limb,V from,V to,float a){
   if(limb<2){float b=ease(a),arch=sinf(pi*b)*sinf(pi*b);return lerp(from,to,b)-V{0,0,.075f*arch};}
   // Lift off the top, withdraw toes past the back of the rung, traverse
   // vertically, and insert from above. The path derives from actual support
   // points, not a preauthored movement sequence.
   float withdraw=ease(a/.22f),insert=ease((a-.70f)/.26f),vertical=ease((a-.18f)/.53f);
   float lift=.045f*(ease(a/.22f)-ease((a-.90f)/.10f));
   V q=lerp(from,to,vertical);q.z-=.140f*(withdraw-insert);q.y+=lift;return q;
 }
 static float ease(float x){x=clamp(x,0.f,1.f);return x*x*x*(10+x*(-15+6*x));}
 teef_char::BodyPose eval(float a,int limb,float bodyEnd,V to)const{
  V p[4];for(int i=0;i<4;i++)p[i]=current_.ladderTarget[i];float b=ease(a);
  if(limb>=0){p[limb]=transit(limb,p[limb],to,a);
  }
  return make(current_.pelvis.y+(bodyEnd-current_.pelvis.y)*b,p);
 }
 bool path(int limb,float dy,V to)const{for(int m=0;m<=80;m++)if(!valid(eval(float(m)/80,limb,dy,to)))return false;return true;}
 bool select(){
  if(level_[2]>=ladder_.goalFoot&&level_[3]>=ladder_.goalFoot){done=true;return false;}
  float best=-1e9;int chosen=-1,bestR=-1;float bestY=current_.pelvis.y;V bestTo{};
  // Select the lagging relative contact based on its current rung and role.
  const float minFoot=std::min(level_[2],level_[3]);float footAvg=.5f*(level_[2]+level_[3]);
  for(int i=0;i<4;i++){if(i>=2&&level_[i]>=ladder_.goalFoot)continue;
   // Try the next real rung, not a pre-authored index. If one is missing,
   // attempt the next available one (within two-rung span) or do not release.
   int r=level_[i]+1;while(r<=level_[i]+2&&!ladder_.available(r))r++;
   if(!ladder_.available(r)||r>level_[i]+2)continue;
   if(i<2&&r>int(minFoot)+8)continue;if(i>=2&&r>ladder_.goalFoot)continue;
   if(i>=2&&r-level_[i==2?3:2]>2)continue;if(i<2&&r-level_[1-i]>2)continue;
   V to=anchor(i,r);
   // Try small pelvis progress concurrently with the swing; no old anchor is
   // translated. Feasibility is evaluated at multiple points for every LOD.
   float target=current_.pelvis.y;
   float avg=footAvg+(i>=2?.5f*(r-level_[i]):0.f),comfort=ladder_.y(0)+avg*ladder_.spacing+height_;
   float wanted=std::clamp(comfort-current_.pelvis.y,0.f,.18f);
   bool ok=false;for(float delta:{wanted,wanted*.5f,0.f})if(path(i,current_.pelvis.y+delta,to)){target=current_.pelvis.y+delta;ok=true;break;}
   if(!ok)continue;
   float offset=i<2?(level_[i]-level_[i+2]-6.0f):(level_[i]-minFoot);
   float score=-offset*1.6f+(i>=2?.15f:0.f)+(i!=lastLimb?.1f:-.55f)+(target-current_.pelvis.y)*2;
   if(score>best){best=score;chosen=i;bestR=r;bestY=target;bestTo=to;}
  }
  if(chosen<0){
   // One more bounded body translation may make the next reachable rung
   // accessible without breaking any of the four existing contacts.
   for(float d:{.035f,.018f})if(path(-1,current_.pelvis.y+d,{})){start(-1,-1,current_.pelvis.y+d,{});return true;}
   blocked=true;return false;
  }
  start(chosen,bestR,bestY,bestTo);return true;
 }
 void start(int i,int r,float body,V to){moving_=i;next_=level_;if(i>=0)next_[i]=r;startPelvis_=current_.pelvis.y;targetPelvis_=body;for(int k=0;k<4;k++)initial_[k]=final_[k]=current_.ladderTarget[k];if(i>=0)final_[i]=to;
  duration_=std::max(.33f,i>=0?(to-initial_[i]).length()/.48f:0.f);duration_=std::max(duration_,fabsf(body-startPelvis_)/.24f);u_=0;active=true;}
public:
 bool done=false,blocked=false,active=false;int lastLimb=-1,transitions=0,skips=0;int rejected=0;
 Controller(unsigned who,Rungs ladder,teef_char::BodyPose base):who_(who),ladder_(ladder),base_(base){
  auto&S=teef_human::population[who].seg;hip_=.5f*(S[4].a.y+S[25].a.y);legLength_=(S[5].a-S[4].a).length()+(S[6].a-S[5].a).length();
  base_.naturalWalk=true;base_.rollingShoe=true;base_.walkingHinge=false;base_.floorQuery=nullptr;base_.ladderTask=true;base_.workTask=false;base_.ladderPlane=ladder_.z;base_.torsoPitch=base_.torsoRoll=base_.torsoYaw=0;base_.headRoll=0;
  V a[4];bool found=false;
  // First admitted stationary four-contact mount, not a floor-to-ladder animation.
  // Pick anatomical fit across all levels rather than favor a single scan.
  for(float fraction:{.90f,.86f,.94f,.82f,.78f})for(int h:{6,7,5}){if(found||!ladder_.available(h)||!ladder_.available(0))continue;height_=fraction*legLength_+.09f;level_={h,h,0,0};for(int i=0;i<4;i++)a[i]=anchor(i,level_[i]);
   auto p=make(ladder_.y(0)+height_,a);if(valid(p)){current_=p;found=true;}}
  if(!found)throw std::runtime_error("no valid starting rack pose");
 }
 bool tick(float dt){if(done||blocked)return true;if(!active&&!select())return true;float n=std::min(1.f,u_+dt/duration_),b=ease(n);V p[4];for(int i=0;i<4;i++)p[i]=initial_[i];
   if(moving_>=0){int i=moving_;p[i]=transit(i,initial_[i],final_[i],n);}
   auto candidate=make(startPelvis_+(targetPelvis_-startPelvis_)*b,p);if(!valid(candidate)){rejected++;blocked=true;return false;}current_=candidate;u_=n;
   if(n>=1){if(moving_>=0){skips+=next_[moving_]-level_[moving_]>1;lastLimb=moving_;transitions++;}level_=next_;active=false;}return true;}
 const auto& pose()const{return current_;}const auto&levels()const{return level_;}const Rungs&ladder()const{return ladder_;}
 int freeLimb()const{return active?moving_:-1;}
};
}
