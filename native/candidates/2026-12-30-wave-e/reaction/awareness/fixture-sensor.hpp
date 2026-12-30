#pragma once
// Bay03's intentionally fictional, source-owned sensory adapter. No player
// camera state, no knowledge of undiscovered sources, no Retina/raytrace claim.
struct FixtureSensor {
 const Piece* pieces;const BayGame*g;int tick;int masked=-1;
 bool maskedNow(int id)const{return id==masked&&tick>=300&&tick<650;}
 std::vector<reaction::Packet> query(int id,reaction::awareness::Agent agent)const{
  if(maskedNow(id))return {};
  double x=0,z=0,risk=0;bool live=false,context=true;
  std::array<double,3> vals{};int channels=3;
  if(id==0){x=-1;z=1;vals[0]=.12;channels=1;}
  else if(id>=1&&id<=2){auto&b=pieces[id-1];if(b.state==Queued)return {};
   x=b.centre.x;z=b.centre.z;live=b.state==Deck||b.state==Clamped||b.state==Air||obstructs(b);context=b.hitTick>=0;
   risk=live?g->severity[id-1]:0;
   vals={b.hitTick==tick?.99:b.dropTick==tick?.87:.08,live?.32:.02,clamp(b.vel.length()*.2f+.03f)};
  }else if(id==3||id==4){int k=id-1;if(tick<g->activated[k])return {};x=k==2?.35:-.35;z=.24;
   live=g->isLive(k,tick);risk=live?g->severity[k]:0;context=tick-g->activated[k]>20;vals={.15,live?(tick-g->activated[k]<25?.95:.42):.04,.04};
  }else if(id==5){x=-2.1;z=.30;channels=1;vals[0]=g->window?.36:.02;}
  else return {};
  if(std::hypot(x-agent.x,z-agent.z)>4.0)return {};
  if(id==5)return {{id,reaction::Flash,vals[0],x,z,false,true,0}};
  std::vector<reaction::Packet> p;
  for(int c=0;c<channels;c++)p.push_back({id,c,vals[c],x,z,live,context,risk});return p;
 }
 // Explicit cue emissions: independent world events may reach perception
 // through the admitted synthetic sensory envelope, not a hidden source scan.
 std::vector<reaction::awareness::Cue> cues(reaction::awareness::Agent agent,bool previousWindow)const{
  std::vector<reaction::awareness::Cue> out;
  auto offer=[&](int id,double x,double z){if(!maskedNow(id)&&std::hypot(x-agent.x,z-agent.z)<=4.0)out.push_back({id});};
  if(tick==0)offer(0,-1,1);
  for(int i=0;i<2;i++){auto&b=pieces[i];if(b.dropTick==tick||b.hitTick==tick||b.catchTick==tick)offer(i+1,b.centre.x,b.centre.z);}
  if(tick==g->activated[2]||tick==420||tick==595||g->completed[2]==tick-1)offer(3,.35,.24);
  if(tick==g->activated[3]||tick==420||tick==595||g->completed[3]==tick-1)offer(4,-.35,.24);
  // Avoid interpreting an initial completed=-1 sentinel as a completion
  // cue. (At tick zero both panels were never observed.)
  if(tick==0)out.erase(std::remove_if(out.begin(),out.end(),[](auto c){return c.source==3||c.source==4;}),out.end());
  if(previousWindow!=g->window)offer(5,-2.1,.30);
  if(tick==650&&masked>=1&&masked<=5){ // cue on the externally unmasked source reappearing
    if(masked==3)offer(3,.35,.24);else if(masked==4)offer(4,-.35,.24);else if(masked<=2)offer(masked,pieces[masked-1].centre.x,pieces[masked-1].centre.z);else offer(5,-2.1,.30);
  }
  return out;
 }
};
