// Source-bound ordinary climbing contacts. Included inside teef_human.
struct LadderContact {V offset{};Quat palm{};};
struct LadderCache{
 std::array<std::array<std::array<LadderContact,4>,3>,10> data;
 LadderCache(){
  auditBuildShoe();
  for(int who=0;who<10;who++){auto&P=population[who];auto&S=P.seg;
   for(int si=0;si<2;si++){int j=1+21*si,k=S[j].a.x<0?0:1;float sign=k?1:-1;V wrist=S[j+2].a;
    V axisAcross=S[j+9].a-S[j+18].a,initial=(S[j+9].b-S[j+9].a).normal();
    V flex=cross(axisAcross,initial).normal();if(flex.dot({-sign,.03f,0})<0){axisAcross=axisAcross*-1;flex=flex*-1;}
    auto q=taskOrient(S[j+2].b-wrist,V{0,.97f,.24f},flex,{0,0,1});
    std::array<Link,43>L{};L[j+2]={q,q.apply(wrist)*-1};
    for(int d=0;d<5;d++){Link parent=L[j+2];for(int a=0;a<3;a++){int b=j+6+3*d+a;V ax=d==0?(axisAcross.normal()+initial*(.62f*sign)).normal():axisAcross.normal();
      auto nq=Quat::spin(ax,.47f*(d==0?.40f:a==2?.77f:1.03f)*(.66f+.11f*d)).then(parent.q);V pt=parent.at(S[b].a);L[b]={nq,pt-nq.apply(S[b].a)};parent=L[b];}}
    for(int l=0;l<3;l++){auto&mesh=P.lod[l];auto&h=data[who][l][k];h.palm=q;V witness{};float best=-1e6;
     for(auto vi:taskPoseCache().goal[who][l][k].use){auto&v=mesh.v[vi];V pt{};for(int w=0;w<4&&v.weight[w];w++)pt=pt+L[v.joint[w]].at(v.p)*(v.weight[w]/255.f);
      if(pt.z>best){best=pt.z;witness=pt;}}
     h.offset={0,-witness.y,-.035f-witness.z};
     auto&ft=data[who][l][k+2];float toe=-1e6;for(auto i:auditShoe[who][l][k])toe=std::max(toe,(mesh.v[i].p-S[j+5].a).z);
     const float dz=toe-.012f;float low=1e6;for(auto i:auditShoe[who][l][k]){V v=mesh.v[i].p-S[j+5].a;if(fabsf(v.z-dz)<=.035f)low=std::min(low,v.y);}
     if(low==1e6)throw std::runtime_error("no source sole contact witness");
     ft.offset={0,.018f-low,-dz};
    }
   }
  }
 }
};
inline const LadderCache&ladderCache(){static const LadderCache c;return c;}
// Approximate upper arm pole remains on the same side of the shaft. Knee
// uses geometric forward bend. Reject unachievable anchors, never move them.
inline bool ladderFit(teef_char::BodyPose&p,unsigned who,int lod){
 if(!p.ladderTask)return true;if(p.workTask||p.tissue||!p.naturalWalk||who>=10)return false;
 const auto&S=population[who].seg;float hip=.5f*(S[4].a.y+S[25].a.y);V origin=p.pelvis-Y*hip;
 for(int si=0;si<2;si++){int j=1+21*si,k=S[j].a.x<0?0:1;float sign=k?1.f:-1.f;
  for(int leg=0;leg<2;leg++){int b=j+leg*3,i=k+2*leg;auto &dest=leg?p.legs[k]:p.arms[k];
   V a=origin+S[b].a,e=p.ladderTarget[i]+ladderCache().data[who][lod][i].offset;
   float u=(S[b+1].a-S[b].a).length(),v=(S[b+2].a-S[b+1].a).length(),d=(e-a).length();
   if(!taskFinite(e)||!taskFinite(a)||!(d<sqrtf(u*u+v*v+2*u*v*cosf(.12f))&&d>sqrtf(u*u+v*v+2*u*v*cosf(leg?2.18f:2.42f))))return false;
   V axis=(e-a).normal();V bend=leg?V{sign*.10f,0,1}:cross(axis,V{-1,-sign*.30f,0});bend=(bend-axis*bend.dot(axis)).normal();if(bend.length()<.99f)return false;
   V m=ik(a,e,a+bend*.25f,u,v);
   if(leg&&m.z>p.ladderPlane+.09f)return false;
   if(!leg){auto frame=taskArmFrame(S[b].a,S[b+1].a,S[b+2].a,S[b+2].b-S[b+2].a,a,m,e,ladderCache().data[who][lod][i].palm,1);
    auto forward=(e-m).normal();auto hand=frame.palm.apply((S[b+2].b-S[b+2].a).normal());if(forward.dot(hand)<.31f)return false;}
   dest[0]=a;dest[1]=m;dest[2]=e;
  }
 }return true;
}
