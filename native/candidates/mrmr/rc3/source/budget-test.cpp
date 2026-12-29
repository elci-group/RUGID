#include "mrmr.hpp"
#include <cassert>
#include <iostream>
using namespace rugid::mrmr;
struct Counts{size_t due=0,overdue=0,normal=0,hard=0,extra=0,maxUpdates=0,globalHardExcess=0;Tick worst=0;};
Counts run(bool adaptive,int cap,int extra,bool idleObserver) {
  Server s;vector<Observer> obs{{0,0,0,5},{1,idleObserver?2:0,0,8}};
  s.gates.push_back({0,1,Matter,4,1e12});s.bodies[10]={0,0,0};s.bodies[11]={0,.5,0};s.bodies[30]={0,0,0};s.bodies[20]={0,12,0,Light,-1,0,.2};s.bodies[21]={1,12,0,Light,-1,0,.8};s.bodies[22]={0,10,0,Sound,-1,0,.4};s.bodies[23]={1,10,0,Sound,-1,0,.7};for(int i=100;i<132;i++)s.bodies[i]={0,double(10+i-100),0};
  s.join(obs);s.advance();Counts out;AdaptiveBudget p{cap,extra};
  for(int i=0;i<600;i++){
    s.advance();auto b=s.schedule(adaptive?&p:nullptr);
    size_t hard=0,normal=0;set<pair<int,int>> unique;
    for(auto&u:b.updates){assert(unique.insert({u.observer,u.entity}).second);assert(u.tick==s.now);if(u.urgent)hard++;else normal++;}
    assert(!adaptive||hard+normal<=size_t(cap)||(hard>size_t(cap)&&normal==0));
    assert(!adaptive||b.globalHardExcess==size_t(max<int>(0,int(hard)-cap)));
    out.due+=b.deferred;out.overdue+=b.overdue;out.hard+=hard;out.normal+=normal;out.extra+=b.adaptiveGranted;out.worst=max(out.worst,b.oldestDebt);out.maxUpdates=max(out.maxUpdates,hard+normal);out.globalHardExcess+=b.globalHardExcess;
  }
  return out;
}
void print(const char*name,Counts c){cout<<name<<","<<c.due<<","<<c.overdue<<","<<c.hard<<","<<c.normal<<","<<c.extra<<","<<c.worst<<","<<c.maxUpdates<<","<<c.globalHardExcess<<"\n";}
int main(){
 cout<<"case,deferred,overdue,hard,normal,adaptive_grants,worst_debt,max_records,hard_excess\n";
 auto idle=run(false,13,0,true),pooled=run(true,13,8,true);print("idle_legacy",idle);print("idle_same_cap",pooled);assert(pooled.overdue<idle.overdue);
 auto main=run(false,13,0,false),main13=run(true,13,8,false),main20=run(true,20,8,false);print("full_legacy",main);print("full_cap13",main13);print("full_cap20",main20);assert(main20.overdue<main.overdue);
 print("hard_pressure",run(true,2,8,false));
 // Identically aged debt across clients rotates the cap rather than starving ID 1.
 Server s;s.bodies[1]={0,12,0,Light};s.bodies[2]={0,13,0,Light};
 s.join({{0,0,0,0},{1,0,0,0}});AdaptiveBudget one{1,1};int count[2]{};
 for(int i=0;i<240;i++){s.advance();auto b=s.schedule(&one);assert(b.updates.size()<=1);for(auto u:b.updates)count[u.observer]++;}
 assert(count[0]>10&&count[1]>10&&abs(count[0]-count[1])<=2);cout<<"tie_rotation "<<count[0]<<" "<<count[1]<<"\n";
 // Sustained overloaded fair service across 32 distinct principals.
 Server many;for(int i=0;i<8;i++)many.bodies[100+i]={0,12.+i,0,Light};
 vector<Observer> clients;for(int i=0;i<32;i++)clients.push_back({i,0,0,0});many.join(clients);
 AdaptiveBudget small{8,1};int service[32]{};int served=0;Tick debt=0;
 for(int i=0;i<600;i++){many.advance();auto b=many.schedule(&small);assert(b.updates.size()<=8);debt=max(debt,b.oldestDebt);for(auto&u:b.updates){assert(!u.urgent);service[u.observer]++;served++;}}
 int lo=*min_element(service,service+32),hi=*max_element(service,service+32);
 cerr<<"observed "<<lo<<" "<<hi<<" "<<served<<" debt "<<debt<<endl;assert(served==4800&&lo>0&&hi-lo<8);cout<<"overload32 "<<lo<<" "<<hi<<" "<<served<<" max_debt "<<debt<<"\n";
 bool invalid=false;try{AdaptiveBudget bad{-1,8};many.schedule(&bad);}catch(const invalid_argument&){invalid=true;}assert(invalid);
 // Near-field urgent obligations remain exact when the shared cap is impossible.
 Server urgent;for(int i=0;i<32;i++)urgent.bodies[100+i]={0,0,0};urgent.join(clients);urgent.advance();auto urgentBatch=urgent.schedule(&small);
 assert(urgentBatch.updates.size()==1024&&urgentBatch.globalHardExcess==1016&&all_of(urgentBatch.updates.begin(),urgentBatch.updates.end(),[](auto&u){return u.urgent;}));cout<<"hard32 "<<urgentBatch.updates.size()<<" overflow "<<urgentBatch.globalHardExcess<<"\n";
 
}
