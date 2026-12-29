#include "mrmr.hpp"
#include "wakefield.hpp"
#include <cassert>
#include <iostream>
#include <random>
using namespace rugid::mrmr;
using namespace std;
set<int> seen(const Batch& b,int user) {
    set<int> ids;
    for(auto &u:b.updates) if(u.observer==user) assert(ids.insert(u.entity).second);
    return ids;
}
int main(){
    Server s;
    s.gates={{0,1,Light,0,4},{1,2,Light|Sound,10,10}};
    s.bodies={{1,{0,-6,2}},{2,{0,-5,0,Light}},{3,{0,-4,0,Sound}}};
    s.join({{10,0,-5,5},{11,1,4,1},{12,2,14,5},{13,3,40,1}});
    s.advance();
    auto b=s.schedule();
    assert(seen(b,11)==set<int>{1} && seen(b,12)==set<int>{2} && seen(b,13).empty());
    assert(s.log(11).empty()&&s.bodies[1].zone==0);
    s.advance(); s.schedule(); s.advance();
    assert(s.gates[0].mask==All && s.bodies[1].zone==1);
    assert(s.log(10).size()==1&&s.log(11).size()==1&&s.log(13).empty());
    assert(s.log(10)[0].state.x==s.log(11)[0].state.x);
    assert(seen(s.schedule(),12)==set<int>{3});
    cout<<"PASS pre-impact warning, shared breach, multi-hop fields, isolation\n";
    Server blocked;
    blocked.gates={{0,1,0,0,5}};
    blocked.bodies[1]={0,-1,2};
    blocked.join({{0,1,1,4},{1,0,-1,4}});
    blocked.advance();
    assert(blocked.bodies[1].v==0&&blocked.log(0).empty()&&seen(blocked.schedule(),0).empty());
    blocked.join({{0,0,-1,4}});
    assert(seen(blocked.schedule(),0)==set<int>{1});
    cout<<"PASS blocked impact and interior handoff\n";
    Server items;
    items.bodies[4]={1,0,0};
    items.join({{1,1,0,0},{2,1,0,0},{3,2,0,1}});
    items.claim(4,{{4,2},{1,3},{2,1}});
    items.claim(4,{{0,2}});
    assert(items.bodies[4].owner==1&&items.log(2).size()==1&&items.log(3).empty());
    assert(items.schedule().criticalExcess==2);
    Replica r;
    items.join({});
    for(int i=0;i<120;i++) items.advance();
    assert(!r.receive(2,items.log(2)[0]));
    assert(r.receive(1,items.log(2)[0])&&!r.receive(1,items.log(2)[0]));
    r.apply(4,0,Body{1,0,0});
    assert(r.latest.at(4).second.owner==1);
    cout<<"PASS contested ownership, zero budget, reconnect, duplicate and stale rejection\n";
    Server fair;
    for(int i=0;i<20;i++) fair.bodies[i]={0,5,0};
    fair.join({{2,0,0,1}});
    set<int> delivered;
    for(int i=0;i<20;i++){
        fair.advance(); auto q=fair.schedule();
        assert(q.updates.size()==1);
        delivered.insert(q.updates.front().entity);
    }
    assert(delivered.size()==20);
    cout<<"PASS fair deferred service under overload\n";
    using rugid::wakefield::Grid;
    Grid water(24,24,.3,-3.6,-3.6);
    Server world;
    world.bodies[5]={0,0,.25};
    world.bodies[6]={0,0,0,Fluid};
    world.join({{9,1,0,5}});
    for(int i=0;i<240;i++){
        assert(water.addRain(0,0,.00001,.4)&&water.step(1./120));
        world.bodies[6].value=water.waterVolume(); // scalar fixture
        world.advance(); assert(world.schedule().updates.empty());
    }
    world.join({{9,0,0,5}});
    auto wet=world.schedule();
    assert(wet.updates.size()==2 && world.bodies[5].x==60);
    assert(abs(wet.updates.back().state.value-.0024)<1e-10);
    cout<<"PASS 240 unseen Wakefield steps, water="<<water.waterVolume()<<" m3, vehicle=60 m\n";
    mt19937 rng(77);
    for(int trial=0;trial<500;trial++){
        Server a;
        int reach[8][8]={};
        for(int i=0;i<8;i++){
            reach[i][i]=All;
            for(int c=1;c<=8;c*=2) a.bodies[16*i+c]={i,0,0,c};
            for(int j=0;j<i;j++) if(rng()%3==0){
                int mask=rng()%16;
                reach[i][j]=reach[j][i]=mask;
                a.gates.push_back({i,j,mask,0,10});
            }
        }
        for(int k=0;k<8;k++) for(int i=0;i<8;i++) for(int j=0;j<8;j++)
            reach[i][j]|=reach[i][k]&reach[k][j];
        vector<Observer> obs;
        for(int i=0;i<8;i++) obs.push_back({i,i,0,40});
        a.join(obs); a.advance(); auto q=a.schedule();
        for(int i=0;i<8;i++){
            auto ids=seen(q,i);
            for(auto [id,e]:a.bodies) assert(bool(ids.count(id))==bool(reach[i][e.zone]&e.channel));
        }
    }
    cout<<"PASS 128000 channel decisions vs independent graph closure\n";
}
