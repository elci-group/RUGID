#pragma once
// Fictional puzzle telemetry. No medical/fire-rescue calibration.
struct BayGame {
 int token=1,selected=-1,keyDest=-1,clearStreak=0,gateStart=-1,finish=-1,peak=0,preempts=0,retained=0;
 int mode,first=-1,handles=0;double integrity=100,aux=100;bool request=false,window=false,field=false,auxFilled=false;
 float gate=0;std::array<int,5> activated{{36,1100,119,119,610}};
 std::array<int,5> limit{{1320,1600,620,780,760}};
 std::array<double,5> severity{{.61,.72,.95,.51,0}};
 std::array<int,5> completed{{-1,-1,-1,-1,-1}};
 explicit BayGame(int m):mode(m){if(m==1){severity[2]=.44;limit[2]=1110;}if(m==2)token=0;if(m==6){severity[2]=.43;severity[3]=.99;limit[3]=620;}}
 bool isLive(int i,int tick)const{return tick>=activated[i]&&completed[i]<0;}
 // Deliberate alternatives for the same one-use source cassette.
 bool enabled(int i,const Piece* p,int tick)const {
  if(!isLive(i,tick))return false;if(i<2)return p[i].state==Deck;
  if(i==2||i==3)return token>0&&p[2].state==Deck;
  return false; // observer can never manufacture external rescue availability
 }
 static const char* label(int x){static const char* n[]={"fragment 1","fragment 2","field relay","reserve relay","external lift"};return x<0?"none":n[x];}
 float value(int i,int tick,const reaction::Observation &o,bool continueTask=false)const {
  if(!o.known||(!o.hazard&&i!=3))return -1;
  // Deadline urgency is user-interface metadata of this fictional game.
  float pressure=std::clamp(1.f-float(limit[i]-tick)/850.f,0.f,1.f);
  return float(o.risk)*1.70f+pressure*.40f+(continueTask?.075f:0.f);
 }
 void update(int t,const Piece*a){
  if(a[0].state==Caught&&completed[0]<0)completed[0]=t;
  if(a[1].state==Caught&&completed[1]<0)completed[1]=t;
  window=mode!=3&&((t>=610&&t<760)||(t>=1490&&t<1855));
  if(t>=limit[2]&&!field)integrity=std::max(0.,integrity-.076);
  if(t>=limit[3]&&!auxFilled)aux=std::max(0.,aux-.040);
 }
 void commit(int id,int tick){assert(token>0&&(id==2||id==3));token--;keyDest=id;completed[id]=tick;if(id==2)field=true;else auxFilled=true;}
};
