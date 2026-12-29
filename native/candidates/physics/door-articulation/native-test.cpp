#include "rugid-door-adapter.hpp"
#include <iostream>
#include <iomanip>
#include <chrono>
#include <random>
#include <cassert>
using namespace teef_door;
unsigned checks=0;void check(bool p,const char*why){++checks;if(!p){std::cerr<<"FAIL #"<<checks<<" "<<why<<"\n";abort();}}
teef_door::Spec swing(uint64_t id=1,bool left=true){
 teef_door::Spec s;s.id=id;double side=left?1.:-1.;s.axis={0,side,0};s.pivot={.62,.65,.84*side};s.centerOfMass={.04,.68,.85*side};s.inertia=12;
 s.leaves={Box{{.04,.63,.85*side},{.54,.38,.045}},Box{{.04,1.12,.85*side},{.47,.19,.018}}};
 s.detents={{.4,14,.06},{.77,17,.07},{1.1,18,.06}};return s;
}
teef_door::Spec rail(uint64_t id=2,double slide=.755,bool side=true){
 teef_door::Spec s;s.id=id;s.kind=Kind::PlugSlide;s.mass=48;s.inertia=48;s.axis={side?1.:-1.,0,0};s.plugAxis={0,0,1};s.plugOffset=s.plugDistance=.125;s.maxQ=.125+slide;
 s.actuation=400;s.staticResistance=35;s.dynamicResistance=20;s.damping=35;s.maxVelocity=.65;s.latchSpeed=.25;
 s.centerOfMass={0,1.1,0};s.leaves={Box{{0,1.1,0},{.35,1.05,.02}}};s.detents={{.45,25,.02}};return s;
}
teef_door::Spec plainSlide(uint64_t id=3){auto s=rail(id);s.kind=Kind::Slide;s.plugOffset=0;s.maxQ=.8;return s;}
void nstep(const teef_door::Spec&s,State&st,const Input&i={},const std::vector<Obstacle>&o={}){
 Output out;check(tick(s,st,i,o,out),"commit");check(st.valid(s),"invariant");check(std::isfinite(out.impactLossJ)&&out.impactLossJ>=0,"contact dissipative");check(std::isfinite(out.frictionLossJ)&&out.frictionLossJ>=0,"friction nonnegative");
}
void testMechanics(const teef_door::Spec&s){
 auto st=initial(s);auto zero=encode(s,st);check(zero.size()==152,"canonical snapshot size");
 for(int t=0;t<120;++t)nstep(s,st,{1,false});
 check(st.latched&&st.q==0,"handle gate");
 for(int t=0;t<60;++t)nstep(s,st,{.32,true});
 // Strong reverse command, then release before reaching any limit.
 for(int t=0;t<250&&st.v>.003;++t)nstep(s,st,{-.15,false});
 for(int t=0;t<200;++t)nstep(s,st);
 check(st.q>.01&&st.q<s.maxQ-.01&&st.v==0&&!st.latched,"intermediate stationary");
 const double mid=st.q;
 for(int t=0;t<600;++t)nstep(s,st);
 check(st.q==mid&&st.v==0,"stable intermediate 5 seconds");
 for(int t=0;t<1000;++t)nstep(s,st,{1,true});
 check(st.q==s.maxQ&&st.v==0,"full open stop");
 for(int t=0;t<1000;++t)nstep(s,st,{-1,true});
 check(st.q==0&&st.latched&&st.v==0,"full close and latch");
 auto b=encode(s,st);State copy=initial(s);check(decode(s,b,copy)&&encode(s,copy)==b,"canonical roundtrip");
 b[33]^=128;auto snap=encode(s,copy);check(!decode(s,b,copy)&&encode(s,copy)==snap,"corrupt no commit");
 auto bad=s;bad.mass+=1;check(!decode(bad,snap,copy),"config mismatch");
 Output o;Input invalid;invalid.open=NAN;check(!tick(s,copy,invalid,{},o)&&encode(s,copy)==snap,"invalid atomic rollback");
 std::cout<<"mechanism id="<<s.id<<" mid="<<mid<<" max="<<s.maxQ<<" final_latch="<<st.latched<<" tests="<<checks<<"\n";
}
int main(){
 std::cout<<std::fixed<<std::setprecision(8);
 auto a=swing(),b=rail(),c=plainSlide(),r=swing(4,false);for(auto s:{a,b,c,r}){check(s.valid(),"valid spec");testMechanics(s);}
 // Signed rotation and exact source path landmarks.
 check((pose(a,.5,a.centerOfMass)-a.centerOfMass).z>0&& (pose(r,.5,r.centerOfMass)-r.centerOfMass).z<0,"outward symmetry");
 auto p=pose(b,.125,{0,0,0});check(p.x==0&&p.z==.125,"full plug no slide");
 auto q=pose(b,b.maxQ,{0,0,0});check(std::abs(q.x-.755)<1e-12&&q.z==.125,"B07/B92 travel");
 auto b23=rail(5,.655,false);q=pose(b23,b23.maxQ,{0,0,0});check(std::abs(q.x+.655)<1e-12&&q.z==.125,"B23 opposite travel");
 auto cable=swing(6);cable.maxQ=1.186823845;check(cable.valid(),"cable signed hinge maxQ");
 // Thin obstruction encountered only in middle of sweep, endpoints both clear.
 auto center=pose(a,.55,{-.35,.63,.85});
 Obstacle thin{1,Box{center,{.005,.15,.005}}};std::vector<Obstacle> obs{thin};
 check(gap(poseBox(a,0,a.leaves[0]),thin.box)>0&&gap(poseBox(a,a.maxQ,a.leaves[0]),thin.box)>0,"endpoints clear");
 auto sw=sweep(a,0,a.maxQ,obs);check(sw.blocker==1&&sw.q>0&&sw.q<a.maxQ,"continuous block between clear endpoints");
 for(int k=0;k<=1000;k++)for(auto l:a.leaves)check(gap(poseBox(a,sw.q*k/1000,l),thin.box)>0,"sweep path separated");
 auto st=initial(a);Output out;
 for(int t=0;t<1000;t++)nstep(a,st,{1,true},obs);
 check(st.contacts>0&&st.q>0&&st.q<a.maxQ&&st.v==0,"repeated blocked no tunnel");
 auto contact=st.q;auto contacts=st.contacts;
 for(int t=0;t<600;t++)nstep(a,st,{-1,true},obs);
 check(st.q==0&&st.latched&&st.contacts>=contacts,"reversal releases obstacle");
 std::cout<<"blocked_q="<<contact<<" sweep_queries="<<sw.queries<<" repeated_contacts="<<contacts<<"\n";
 // Detents resist a moderate command that moves a panel outside a detent.
 auto det=initial(a),free=initial(a);det.latched=free.latched=false;det.q=.4;free.q=.62;
 for(int t=0;t<30;t++){nstep(a,det,{15./a.actuation,false});nstep(a,free,{15./a.actuation,false});}
 check(det.q==.4&&det.v==0&&free.q>.62,"detent resistance exceeds plain static friction");
 // Intermediate guide damage is functional before the terminal jam.
 auto healthy=initial(a),bent=initial(a);
 nstep(a,bent,{0,false,{0,-9.80665,0},{{Zone::HingeOrGuide,200,0,a.centerOfMass,{0,0,-1}}}});
 check(bent.guide>0&&bent.guide<.85&&!bent.jammed,"partly bent hinge");
 for(int t=0;t<30;t++){nstep(a,healthy,{.7,true});nstep(a,bent,{.7,true});}
 check(healthy.q>bent.q&&healthy.v>bent.v&&bent.q>0,"binding reduces travel and velocity before jamming");
 std::cout<<"detent_q="<<det.q<<" free_q="<<free.q<<" healthy_q="<<healthy.q<<" bent_q="<<bent.q<<"\n";
 // Guide binding and skin damage separate, persistent dents and paint on a closed panel.
 st=initial(a);
 nstep(a,st,{0,false,{0,-9.80665,0},{{Zone::Skin,105,0,a.centerOfMass,{0,0,-1}}}});
 check(st.latched&&st.dent>0&&st.paint>0&&st.guide==0&&!st.jammed,"cosmetic only");
 auto def=dentVertex(st,a.centerOfMass);check(std::abs((def-a.centerOfMass).norm()-st.dent)<1e-12&&def.z<a.centerOfMass.z,"inward localized dent");
 check((dentVertex(st,a.centerOfMass+Vec{1,0,0})-(a.centerOfMass+Vec{1,0,0})).norm()==0,"distant panel intact");
 double initialDent=st.dent;
 nstep(a,st,{1,true});
 for(int t=0;t<120;++t)nstep(a,st,{1,true});
 check(st.q>0&&st.dent==initialDent,"cosmetic door remains operable");
 nstep(a,st,{0,false,{0,-9.80665,0},{{Zone::HingeOrGuide,500,0,a.centerOfMass,{0,0,-1}}}});
 check(st.jammed&&st.guide==1&&st.v==0,"damaged hinge jams");
 double jam=st.q;for(int t=0;t<200;t++)nstep(a,st,{-1,true});
 check(st.q==jam&&st.jammed,"jam persistent");
 auto lat=initial(a);nstep(a,lat,{0,false,{0,-9.80665,0},{{Zone::Latch,400,0,a.centerOfMass,{0,0,-1}}}});
 check(!lat.latched&&lat.latchDamage==1&&!lat.jammed,"latch broken only");
 for(int t=0;t<100;t++)nstep(a,lat,{0,false,{0,-9.80665,8}});
 check(lat.q>0&&!lat.latched,"broken latch opens under vehicle acceleration");
 std::cout<<"dent_mm="<<st.dent*1000<<" jam_q="<<jam<<" damaged_latch_q="<<lat.q<<"\n";
 // Real RUGID coordinate convention and 120Hz adapter; compare moving chassis
 // translation/orientation to mesh/collider pose and native input projection.
 ChassisFrame f;f.origin={117,42,-28};f.forward=dir(.6f);f.side=f.forward.side();check(f.valid(),"native right handed chassis");
 auto x=initial(a);for(int t=0;t<70;t++){check(nativeTick(a,x,f,.75,true,{0,0,0},{0,-9.80665f,0},{},{},out),"native tick");}
 V rest=toRugid(a.centerOfMass),world=nativeDoorVertex(a,x,f,rest);
 check((f.local(world)-pose(a,x.q,fromRugid(rest))).norm()<2e-5,"RUGID world transform");
 auto worldbox=poseBox(a,x.q,a.leaves[0]);Box ob=worldbox;ob.c=fromRugid(f.world(ob.c));for(auto&v:ob.axis)v=fromRugid(f.forward)*v.x+fromRugid(f.up)*v.y+fromRugid(f.side)*v.z;
 auto restored=localBox(f,ob);check((restored.c-worldbox.c).norm()<2e-5&&goodBox(restored),"native collider coordinates");
 // Per-door world diffs, replay across checkpoints, negative/stale tests.
 Registry registry{{a.id,a},{b.id,b},{c.id,c}};World base{{a.id,initial(a)},{b.id,initial(b)},{c.id,initial(c)}},w=base;
 for(int t=0;t<321;t++)nstep(a,w.at(a.id),{.5,true});
 auto d=diff(registry,base,w);check(d.size()==1,"sparse changed doors only");
 auto patched=base;check(apply(registry,patched,d)&&encode(a,patched.at(a.id))==encode(a,w.at(a.id)),"diff exact");
 check(!apply(registry,patched,d),"reject stale base");
 auto wrong=d;wrong[0].record[80]^=1;auto orig=base;check(!apply(registry,orig,wrong)&&diff(registry,orig,base).empty(),"corrupt delta atomic");
 uint64_t replayHash=0;
 for(int pass=0;pass<2;++pass){
  auto z=initial(a);std::mt19937 gen(20261228);
  for(int t=0;t<6000;t++){
   Input input;input.open=(int(gen()%201)-100)*.01;input.handle=true;input.effectiveAcceleration={double(gen()%21)*.1-1,-9.80665,double(gen()%21)*.1-1};
   if(t==1877)input.impacts.push_back({Zone::Skin,90,5,a.centerOfMass,{0,0,-1}});
   nstep(a,z,input);
   if(t%120==119){auto e=encode(a,z);State other=initial(a);check(decode(a,e,other),"decode checkpoint");z=other;}
  }
  auto h=hash(encode(a,z));if(!pass)replayHash=h;else check(h==replayHash,"replay exact");
 }
 // Door count scaling on 1000 independent doors; host native runtime only.
 const auto start=std::chrono::steady_clock::now();std::vector<teef_door::Spec> specs;std::vector<State> states;
 for(uint64_t k=0;k<1000;k++){specs.push_back(swing(k+1000,k%2));states.push_back(initial(specs.back()));}
 for(int t=0;t<120;++t)for(unsigned k=0;k<1000;++k){check(tick(specs[k],states[k],{t<60?.35:0.,true}, {},out),"batch native step");}
 double secs=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
 std::cerr<<"host_1000_doors_120_ticks_ms="<<secs*1000<<" state_object_bytes="<<sizeof(State)<<" canonical_record_bytes="<<encode(a,st).size()<<"\n";
 std::cout<<"PASS checks="<<checks<<" replay_hash="<<replayHash<<"\n";
}
