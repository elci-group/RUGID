#include "cadence.hpp"
#include <cassert>
#include <iostream>
using namespace antix;
int main(){
 for(double load:{0.,.5,1.}){
  Cadence c;int checks=0,last=-100;
  for(int t=0;t<3600;t++){auto p=c.update(t,{1,load,0,0,0});if(p.kind!=Review::None){assert(t-last>=15);last=t;checks++;}}
  std::cout<<"load "<<load<<" reviews "<<checks<<" / minute\n";
 }
 Cadence c;int strategic=0;for(int t=0;t<200;t++){uint64_t v=t<5?1:t<8?2:3;auto p=c.update(t,{v,1,0,0,0});if(p.kind==Review::Strategic){strategic++;assert(t==0||t==17);if(t==17)assert(p.revision==3);}}
 assert(strategic==2);
 int guards=0;for(int k=0;k<4;k++){Cadence f;try{if(k==0)f.update(1,{1,0,0,0,0});if(k==1)f.update(0,{0,0,0,0,0});if(k==2)f.update(0,{1,NAN,0,0,0});if(k==3){f.update(0,{2,0,0,0,0});f.update(1,{1,0,0,0,0});}assert(false);}catch(std::invalid_argument&){guards++;}}
 assert(guards==4);
 try{Cadence bad({1,60,12,90});assert(false);}catch(std::invalid_argument&){guards++;}
 Cadence slow({20,75,15,100});int slowCount=0;for(int t=0;t<3600;t++)slowCount+=slow.update(t,{1,0,0,0,0}).kind!=Review::None;assert(slowCount==48);
 Cadence phase;bool advanced=false;for(int t=0;t<120;t++){auto p=phase.update(t,{1,.6,0,0,0,true});advanced|=p.phaseAdvanced;}assert(advanced);std::cout<<"cue coalescing, minimum interval, revision validation, five invalid guards, profile and late-step scheduling passed\n";
}
