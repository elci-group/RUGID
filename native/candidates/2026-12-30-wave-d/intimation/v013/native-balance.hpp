#pragma once
// Reduced-order game model based on actual accepted source rig points.
// Fixed segment mass fractions are illustrative body-mass allocations,
// normalized independently of individual human anthropometry.
struct MassPoint {V p;double mass;};
struct BalanceSample{
 bool valid=false;V com{},cop{},root{};double mass=0,height=0,ix=0,iz=0,payload=0,gripError=0;
 std::vector<ri::P> hull;
};
inline double cross2(ri::P a,ri::P b,ri::P c){return (b.x-a.x)*(c.z-a.z)-(b.z-a.z)*(c.x-a.x);}
inline std::vector<ri::P> convexSupport(std::vector<ri::P> p){
 std::sort(p.begin(),p.end(),[](ri::P a,ri::P b){return a.x<b.x||(a.x==b.x&&a.z<b.z);});p.erase(std::unique(p.begin(),p.end(),[](ri::P a,ri::P b){return a.x==b.x&&a.z==b.z;}),p.end());if(p.size()<3)return p;
 std::vector<ri::P> h;for(auto q:p){while(h.size()>=2&&cross2(h[h.size()-2],h.back(),q)<=1e-13)h.pop_back();h.push_back(q);}size_t l=h.size();
 for(int j=int(p.size())-2;j>=0;j--){auto q=p[j];while(h.size()>l&&cross2(h[h.size()-2],h.back(),q)<=1e-13)h.pop_back();h.push_back(q);}h.pop_back();return h;
}
inline ri::P projectSupport(const std::vector<ri::P>&h,ri::P q){
 if(h.empty())return q;if(h.size()==1)return h[0];bool inside=h.size()>2;ri::P best=h[0];double err=(best-q).flat();
 for(size_t i=0;i<h.size();i++){auto a=h[i],b=h[(i+1)%h.size()],d=b-a;inside&=cross2(a,b,q)>=-1e-10;double den=d.dot(d),t=den>1e-12?ri::clamp((q-a).dot(d)/den,0,1):0.;auto f=a+d*t;double e=(q-f).flat();if(e<err){best=f;err=e;}}
 return inside?q:best;
}
inline BalanceSample measureBalance(const teef_char::BodyPose&p,const teef_human::GroundReport&r,const AcceptedSensorSample&s,unsigned who,double bodyMass){
 BalanceSample out{};if(!r.valid||!s.valid)return out;auto&S=teef_human::population[who].seg;
 std::vector<MassPoint> points;auto put=[&](V v,double frac){points.push_back({v,bodyMass*frac/1.008});};
 // 15-segment point aggregate: broad segment groups only. Mass centroids
 // source-aligned but coefficients are illustrative (not subject-calibrated).
 put(p.pelvis+(p.chest-p.pelvis)*.57f,.435);put(p.neck+Y*.13f+p.right*p.headSide,.081);
 for(int si=0;si<2;si++){
  int j=1+si*21,k=S[j].a.x<0?0:1,b=j+3;
  V a=p.arms[k][0],m=p.arms[k][1],e=p.arms[k][2];
  put(a+(m-a)*.44f,.027);put(m+(e-m)*.43f,.016);put(e+(e-m).normal()*.055f,.006);
  int z=k?unsigned(ri::Region::RightHip):unsigned(ri::Region::LeftHip);V hip=s.points[z],knee=s.points[z+1],ankle=s.points[z+2];
  put(hip+(knee-hip)*.43f,.141);put(knee+(ankle-knee)*.43f,.043);
  auto q=teef_human::shoeWorld(p,k);put(ankle+q.apply((S[b+2].b-S[b+2].a)*.48f)-Y*.02f,.013);
  if(p.payloadMass>0)out.gripError=std::max(out.gripError,double((p.arms[k][2]-p.carryHandle[k]).length()));
 }
 if(p.payloadMass>0)points.push_back({p.carryCentre,p.payloadMass});
 double mass=0;V moment{};for(auto m:points){if(!(m.mass>0)||!std::isfinite(m.p.x+m.p.y+m.p.z))return {};mass+=m.mass;moment=moment+m.p*float(m.mass);}
 if(mass<=0||std::abs(mass-(bodyMass+p.payloadMass))>.001)return {};
 out.com=moment/float(mass);out.mass=mass;out.payload=p.payloadMass;out.root=p.root;out.cop=r.centre;out.height=std::clamp(double(out.com.y-out.cop.y),.55,1.35);
 for(auto m:points){V d=m.p-out.com;out.ix+=m.mass*(double(d.y)*d.y+double(d.z)*d.z);out.iz+=m.mass*(double(d.y)*d.y+double(d.x)*d.x);}
 std::vector<ri::P> pts;for(int k=0;k<2;k++)if(r.vertical[k]>1e-8)for(auto c:r.cells[k])if(c.vertical>1e-7)pts.push_back({c.world.x,0,c.world.z});
 out.hull=convexSupport(std::move(pts));out.valid=!out.hull.empty()&&std::isfinite(out.ix+out.iz)&&out.ix>1&&out.iz>1;return out;
}
class BalanceController{
 ri::P filteredV_{};double pitch_=0,roll_=0,pitchRate_=0,rollRate_=0,side_=0,fore_=0;bool ready_=false;
 static double approach(double a,double b,double d){return a+ri::clamp(b-a,-d,d);}
 static double rotateLean(double angle,double&rate,double target,double inertia,double dt){
   double desiredRate=ri::clamp((target-angle)/.14,-.8,.8);rate=approach(rate,desiredRate,std::min(3.,24./inertia)*dt);
   return approach(angle,target,std::max(.002,std::abs(rate))*dt);
 }
public:
 ri::BalanceAdvice propose(const BalanceSample&now,const BalanceSample&prior,const ri::Sample&s,ri::Intent i,double dt){
  if(!now.valid||!prior.valid||!(dt>0&&dt<=.05&&std::isfinite(dt)))throw std::invalid_argument("ordinary balance observation");
  ri::BalanceAdvice a;a.enabled=a.known=true;a.mass=now.mass;a.height=now.height;a.forceBudget=165;
  // Distinct from the user's path direction: select a sustainable ordinary pace
  // and resolve actual momentum under the existing contact/reach authority.
  a.cruise=std::min(i.velocity.flat(),.94*sqrt(75./now.mass));
  ri::P com{now.com.x,0,now.com.z},cop{now.cop.x,0,now.cop.z},root{s.state.root.x,0,s.state.root.z};
  ri::P v{(now.com.x-prior.com.x)/dt,0,(now.com.z-prior.com.z)/dt};if(!ready_){filteredV_=s.state.velocity;ready_=true;}
  filteredV_=ri::lerp(filteredV_,ri::limit(v,2.8),.36);
  double omega=sqrt(9.81/now.height);ri::P capture=com+filteredV_/omega;
  ri::P desired=ri::limit(i.velocity,a.cruise),wantA=ri::limit((desired-s.state.velocity)/.18,a.forceBudget/a.mass);
  ri::P required=com-wantA/(omega*omega),admitted=projectSupport(now.hull,required);
  auto contact=ri::limit((com-admitted)*(omega*omega),4.2);
  a.requiredCopError=(required-admitted).flat();a.captureError=(capture-projectSupport(now.hull,capture)).flat();
  a.comX=com.x;a.comZ=com.z;a.copX=cop.x;a.copZ=cop.z;a.captureX=capture.x;a.captureZ=capture.z;a.supportX=admitted.x;a.supportZ=admitted.z;a.contactAX=contact.x;a.contactAZ=contact.z;
  ri::P fw=ri::rotate({0,0,1},s.state.yaw),right=ri::rotate({1,0,0},s.state.yaw);
  // Small forecast shift of next voluntary placement, not a new support anchor.
  // The original terrain/reach solver may reject a proposed foothold.
  ri::P bias=right*ri::clamp((capture-root).dot(right)*.18,-.042,.042)+fw*ri::clamp(((capture-root).dot(fw)-s.state.velocity.flat()*.30)*.10,-.025,.030);
  a.stepX=bias.x;a.stepZ=bias.z;
  double loadMoment=(now.payload/now.mass)*.31;
  double pitchTarget=ri::clamp(atan2(wantA.dot(fw),9.81)*.44-loadMoment/.48,-.13,.13);
  double rollTarget=ri::clamp(-atan2(wantA.dot(right),9.81)*.5-((cop-com).dot(right)*.20),-.10,.10);
  pitch_=rotateLean(pitch_,pitchRate_,pitchTarget,now.ix,dt);roll_=rotateLean(roll_,rollRate_,rollTarget,now.iz,dt);
  double foreTarget=ri::clamp(-.60*loadMoment+.009*wantA.dot(fw),-.040,.028);
  double sideTarget=ri::clamp((cop-com).dot(right)*.12,-.028,.028);
  fore_=approach(fore_,foreTarget,.18*dt);side_=approach(side_,sideTarget,.16*dt);
  a.leanPitch=pitch_;a.leanRoll=roll_;a.pelvisForward=fore_;a.pelvisSide=side_;return a;
 }
};
