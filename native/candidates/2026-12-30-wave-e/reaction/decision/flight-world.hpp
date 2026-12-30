#pragma once
using ri::P;
enum Act{Undecided=-1,Engage=0,Retreat=1,NoAction=2};
const char* actName(int n){return n==Engage?"ENGAGE":n==Retreat?"RETREAT":n==NoAction?"HOLD":"ASSESS";}
struct Gate{float x,z,half,open=0;bool allowed=false;};
struct WallSolid{V c,h;};
// Partitions physically tie both gate frames into the hall and prevent
// walking around a closed shutter into the tested route chamber.
static const std::array<WallSolid,4> partitionWalls{{
 {{-2.28f,1.38f,3.35f},{.56f,1.38f,.085f}},
 {{-.048f,1.38f,3.35f},{.118f,1.38f,.085f}},
 {{.080f,1.38f,5.685f},{.070f,1.38f,2.335f}},
 {{2.39f,1.38f,5.65f},{.48f,1.38f,.085f}}
}};
struct SceneState{
 Gate control{-.93f,3.35f,.70f},withdraw{1.03f,5.65f,.77f};Piece token;
 float bench=0,initialBench=0;bool controlSet=false,tokenReady=false,broken=false,retreated=false;
 bool controlResource=true,routeAvailable=true;double hazard=.62,routeRisk=.90,effortWeight=1.5;
 double reserve=100,observedRisk0=-1,observedRisk1=-1,score0=-1,score1=-1;int decision=Undecided;
 bool newRouteCue=false;
 explicit SceneState(const teef_char::BodyPose&pose): token{} {token.geom=work011::fixture(pose,8,false);token.centre=token.geom.start;}
 bool routeOpen(int act)const{return act==Engage?control.open>=1:withdraw.open>=1;}
 static double cost(int act,double observedRisk,double effortWeight){
  // Unitless expected game cost. Distinct time/effort tradeoffs; not real-world danger odds.
  return (act==Engage?10.:8.)+8.*observedRisk+effortWeight*(act==Engage?.80:.65);
 }
};
void simulateToken(SceneState&w,int tick){
 auto &p=w.token;auto&g=p.geom;
 if(tick==36){p.state=Air;p.centre=g.start+Y*1.75f;p.dropTick=tick;}
 if(p.state==Air){p.vel=p.vel-Y*(9.81f*bayDt);p.centre=p.centre+p.vel*bayDt;
  if(p.centre.y<=g.start.y){p.centre.y=g.start.y;if(!p.taps)p.hitTick=tick;p.taps++;p.vel.y=-p.vel.y*.16f;if(p.vel.y<.23f){p.state=Deck;p.vel={};w.tokenReady=true;}}}
}
static bool inSolid(const std::vector<V>&pts,V c,V h,float &maxPen){
 float worst=0;for(auto p:pts){V d=p-c;worst=std::max(worst,std::min({h.x-fabsf(d.x),h.y-fabsf(d.y),h.z-fabsf(d.z)}));}maxPen=std::max(maxPen,worst);return worst>.004f;
}
