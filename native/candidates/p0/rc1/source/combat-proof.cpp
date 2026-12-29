#define main prior_playthrough_main
#include "play.cpp"
#undef main
#include "combat_test.hpp"
#include <fstream>
#include <iomanip>
#include <cstring>
using teef_combat_motion::Pose;
using teef_combat_motion::J;
float mag(J a,J b){return hypotf(hypotf(a.x-b.x,a.y-b.y),a.z-b.z);}
float jump(const Pose&a,const Pose&b){float r=mag(a.hip,b.hip);for(int j=0;j<2;j++){r=max(r,mag(a.hand[j],b.hand[j]));r=max(r,mag(a.elbow[j],b.elbow[j]));r=max(r,mag(a.foot[j],b.foot[j]));}return r;}
Pose raw(const Combat&s,float t,int i){if(i==0){bool cyclic=s.action==Combat::Idle||s.action==Combat::Breathe||s.action==Combat::Block;float clock=t*(s.action==Combat::Breathe?.64f:s.action==Combat::Block?.71f:1.19f),phase=cyclic?clock-floorf(clock):s.actionSpan>0?clamp((s.actionSpan-s.actionTime-dt)/s.actionSpan):0.f;auto d=Combat::moves[s.action];float contact=d.startup>0&&d.total>0?float(d.startup)/d.total:-1.f;return teef_combat_motion::sample(s.lost?0:s.action,s.lost?0:s.variant,s.lost?0:phase,contact);}int j=i-1;auto&a=s.foes[j];float w=clamp(a.windup),stagger=clamp(a.stagger);int cue=j?Combat::JabR:Combat::JabL;auto d=Combat::moves[cue];float impact=float(d.startup)/d.total;float clock=t*(.77f+.19f*j)+j*.41f;bool firing=w>0||a.swingVisual>0;int m=firing?cue:stagger>0?Combat::Block:Combat::Idle;float phase=firing?(w>0?impact*(1-w):impact+(1-impact)*clamp(1.f-a.swingVisual/17.f)):clock-floorf(clock);auto md=Combat::moves[m];float c=md.startup>0&&md.total>0?float(md.startup)/md.total:-1.f;return teef_combat_motion::sample(a.hp<=0?0:m,a.hp<=0?0:(3+j*11)%teef_combat_motion::variants,a.hp<=0?0:phase,c);}
bool exact(Pose a,Pose b){return jump(a,b)==0&&a.yaw==b.yaw&&a.lean==b.lean&&a.pitch==b.pitch&&a.breath==b.breath&&a.roll[0]==b.roll[0]&&a.roll[1]==b.roll[1]&&a.actionShape==b.actionShape;}
void state(std::ofstream&o,const Game&g,int caseid,int k){const auto&s=g.fight;o<<caseid<<','<<k<<','<<g.time<<','<<g.mode<<','<<g.score<<','<<s.active<<','<<s.action<<','<<s.variant<<','<<s.actionTicks<<','<<s.motionSerial<<','<<s.actionTime<<','<<s.hp<<','<<s.stamina<<','<<s.won<<','<<s.lost<<','<<s.p.x<<','<<s.p.y<<','<<s.p.z<<','<<s.yaw<<','<<s.recover<<','<<s.target<<','<<s.defense;for(auto&a:s.foes)o<<','<<a.hp<<','<<a.p.x<<','<<a.p.y<<','<<a.p.z<<','<<a.yaw<<','<<a.swing<<','<<a.swingVisual<<','<<a.stagger<<','<<a.windup<<','<<a.rest;o<<','<<s.feedback<<'\n';}
int main(int argc,char**argv){bool on=argc>1&&atoi(argv[1])!=0;setenv("TEEF_COMBAT_CONTINUITY",on?"1":"0",1);assert(teef_human::load());Park w;w.load();assert(checkCombat(w)==0);Game g(w);Frame f(w,true);f.resolution(0);f.useLuminar=true;f.useLuminarMoving=true;f.useLuminarLiveOcclusion=true;std::ofstream out(on?"candidate-state.csv":"legacy-state.csv");out<<std::setprecision(9);std::ofstream detail(on?"candidate-pose.csv":"legacy-pose.csv");detail<<std::setprecision(9);detail<<"case,tick,actor,raw_step,visual_step,contact_exact,transition,pose_error\n";std::ofstream solved(on?"candidate-solved.csv":"legacy-solved.csv");solved<<"case,tick,actor,raw_span,visual_span,raw_ground,visual_ground,raw_link_residual,visual_link_residual\n";unsigned count=0,events=0,exactContacts=0,changed=0;float maxRaw=0,maxNew=0;double sumRaw=0,sumNew=0;
 for(int c=0;c<3;c++){g.reset(c);g.r.place(w,g.practicePads[c],0);Controls prev{};Pose lastRaw[3]{},lastNew[3]{};teef_char::BodyPose oldA[3]{},oldB[3]{};bool valid=false;unsigned prevTransition[3]{};
  for(int k=0;k<1200;k++){Controls in{};in.fight.squareUp=1; // prerecorded controller state sequence for game animation QA
   in.fight.triangle=(k%110>=25&&k%110<52);in.fight.breath=(k%150>=90&&k%150<118);
   in.fight.square=(k%67==6||k%67==7);in.fight.circle=(k%83>=35&&k%83<38);
   g.button(in,prev);prev=in;g.tick(in);state(out,g,c,k);if(!g.fight.active)continue;
   auto&s=g.fight;for(int i=0;i<3;i++){Pose r=raw(s,g.time,i),v=on?s.visual[i].current:r;assert(!on||s.visual[i].valid);bool event=false;if(i==0){auto d=Combat::moves[s.action];event=d.startup>0&&s.actionTicks<=d.total-d.startup+1&&s.actionTicks>=d.total-d.startup-1;}else{auto&a=s.foes[i-1];event=(a.windup>0||a.swingVisual>0)&&((a.swing<=2&&a.swing>0)||a.swingVisual>=16);}
    if(event){assert(exact(r,v));exactContacts++;}if(!exact(r,v))changed++;
    if(valid){float d=jump(r,lastRaw[i]),n=jump(v,lastNew[i]);bool tr=on&&s.visual[i].transitions!=prevTransition[i];if(tr)events++;count++;maxRaw=max(d,maxRaw);maxNew=max(n,maxNew);sumRaw+=d;sumNew+=n;detail<<c<<','<<k<<','<<i<<','<<d<<','<<n<<','<<event<<','<<tr<<','<<jump(r,v)<<'\n';}
    f.eye=s.p+V{0,2,-3};const auto pos=i?s.foes[i-1].p:s.p;const auto yaw=i?s.foes[i-1].yaw:s.yaw;const auto down=i?s.foes[i-1].hp<=0:s.lost;const float wup=i?clamp(s.foes[i-1].windup):0,st=i?clamp(s.foes[i-1].stagger):0;auto poseA=teef_combat_art::posedBody(f,pos,yaw,s.action,0,wup,st,down,i,s.variant,0,&r),poseB=teef_combat_art::posedBody(f,pos,yaw,s.action,0,wup,st,down,i,s.variant,0,&v,on&&down?s.visual[i].downBlend():-1.f);
    auto span=[&](const teef_char::BodyPose&a,const teef_char::BodyPose&b){float m=0;for(int j=0;j<2;j++)for(int q=0;q<3;q++){m=max(m,((a.arms[j][q]-a.root)-(b.arms[j][q]-b.root)).length());m=max(m,((a.legs[j][q]-a.root)-(b.legs[j][q]-b.root)).length());}return m;};
    auto ground=[&](const teef_char::BodyPose&a){if(down)return 0.f;float err=0;for(int j=0;j<2;j++){auto p=a.legs[j][2];err=max(err,w.floor(p)+.104f-p.y);}return err;};
    auto links=[&](const teef_char::BodyPose&a){float h=i==1?1.022f:i==2?1.047f:.99f;float err=0;for(int j=0;j<2;j++){err=max(err,fabsf((a.arms[j][1]-a.arms[j][0]).length()-.253f*h));err=max(err,fabsf((a.arms[j][2]-a.arms[j][1]).length()-.25f*h));err=max(err,fabsf((a.legs[j][1]-a.legs[j][0]).length()-.397f*h));err=max(err,fabsf((a.legs[j][2]-a.legs[j][1]).length()-.424f*h));}return err;};
    if(valid)solved<<c<<','<<k<<','<<i<<','<<span(poseA,oldA[i])<<','<<span(poseB,oldB[i])<<','<<ground(poseA)<<','<<ground(poseB)<<','<<links(poseA)<<','<<links(poseB)<<'\n';
    oldA[i]=poseA;oldB[i]=poseB;prevTransition[i]=s.visual[i].transitions;lastRaw[i]=r;lastNew[i]=v;
   }valid=true;
   if(on&&c==0&&(k==28||k==51||k==74||k==117||k==798||k==812||k==829)){auto save=s.visual[0].valid;for(int mode=0;mode<2;mode++){bool prev[3];for(int i=0;i<3;i++){prev[i]=s.visual[i].valid;if(mode==0)s.visual[i].valid=false;}f.draw(g);std::string name="motion-"+std::to_string(k)+"-"+std::to_string(mode)+".jpg";std::string cmd="convert -size "+std::to_string(f.width)+"x"+std::to_string(f.height)+" -depth 8 RGBA:- -alpha off -quality 88 "+name;FILE*out=popen(cmd.c_str(),"w");assert(fwrite(f.image.data(),4,f.image.size(),out)==f.image.size()&&pclose(out)==0);for(int i=0;i<3;i++)s.visual[i].valid=prev[i];}assert(s.visual[0].valid==save);}
  }
 }
 printf("count %u transitions %u exact_contact_frames %u changed %u raw_max %.7f visual_max %.7f raw_mean %.7f visual_mean %.7f\n",count,events,exactContacts,changed,maxRaw,maxNew,sumRaw/count,sumNew/count);
}
