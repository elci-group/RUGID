#include "boing.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <chrono>
#include <algorithm>
#include <cstring>
Input flat(){ return {{},0,0,0,{1,1,1,1}}; }
struct Rig {
    Setup s{}; State x{}; Output o{}; Input prev=flat();
    explicit Rig(unsigned id=0){assert(boing_preset(id,&s));}
    void step(Input u,double dt=1./240){
        int ok=boing_step(&s,&x,&prev,&u,dt,&o);
        assert(ok);
        for(int i=0;i<4;i++)assert(o.normal[i]>=0 && o.power[i]>=0);
        prev=u;
    }
    void hold(Input u,int n=1200){while(n--)step(u);}
};
Input bump(double time,bool skew){
    auto u=flat();
    for(int i=0;i<4;i++){
        double z=(time-.25-(i/2)*.30-(skew?(i%2)*.09:0))/.17;
        if(z>0&&z<1)u.road[i]=.035*(1-std::cos(6.283185307179586*z));
    }
    return u;
}
int main(){
    for(int id=0;id<6;id++){
        Rig r(id); r.hold(flat());
        double mass=r.s.mass,N=0;
        for(int i=0;i<4;i++){mass+=r.s.wheel[i].mass;N+=r.o.normal[i];}
        assert(std::abs(N-mass*9.80665)<1e-7);
        for(double q:r.x.q)assert(std::abs(q)<1e-10);
        double peak=0,roll=0;
        for(int k=1;k<=1440;k++){
            r.step(bump(k/240.,true));
            peak=std::max(peak,std::abs(r.x.q[0]));
            roll=std::max(roll,std::abs(r.x.q[2]));
        }
        assert(peak>.001&&roll>.001&&std::abs(r.x.q[0])<.002);
        printf("profile %d   peak heave %.2f mm   peak roll %.3f deg\n",id,peak*1000,roll*57.29578);
    }
    Rig brake,corner,load;
    auto u=flat();u.ax=-6;brake.hold(u);
    assert(brake.x.q[1]<0&&brake.o.normal[0]>brake.o.normal[2]);
    u=flat();u.ay=5;corner.hold(u);
    assert(corner.x.q[2]>0&&corner.o.normal[1]>corner.o.normal[0]);
    u=flat();u.payload=400;load.hold(u);
    assert(load.x.q[0]<-.025);
    printf("400 kg payload   settled heave %.2f mm\n",load.x.q[0]*1000);
    Rig drop;u=flat();u.road[0]=-.18;drop.step(u);
    assert(drop.o.normal[0]==0);
    drop.hold(flat()); assert(drop.o.normal[0]>0);
    Rig air; air.x.q[0]=.20;
    for(int i=3;i<7;i++)air.x.q[i]=.20;
    air.step(flat());for(double n:air.o.normal)assert(n==0);
    air.hold(flat());assert(std::abs(air.x.q[0])<.001);
    Rig symmetric;
    for(int k=1;k<=480;k++){symmetric.step(bump(k/240.,false));assert(std::abs(symmetric.x.q[2])<1e-12);}
    Rig good,bad,hot,customised;
    hot.x.heat[0]=170;
    customised.s.wheel[0].compression.half*=.5;
    for(auto p:{&good,&bad,&hot,&customised})p->x.v[3]=.2;
    u=flat();u.health[0]=0;bad.prev=u;bad.step(u);
    good.step(flat());hot.step(flat());customised.step(flat());
    assert(bad.x.heat[0]==0&&good.x.heat[0]>0&&hot.o.power[0]<good.o.power[0]);
    assert(customised.o.support[0]<good.o.support[0]);
    Rig endurance;
    for(int k=1;k<=240*120;k++){
        u=flat();u.road[0]=.025*std::sin(k*.2);endurance.step(u);
    }
    assert(endurance.x.heat[0]>45);
    printf("120 s rough road   front left temperature rise %.2f K\n",endurance.x.heat[0]);
    Rig slow,fast,replay;
    for(int i=0;i<90;i++){
        auto a=slow.prev;auto b=bump((i+1)/30.,true);
        slow.step(b,1./30);replay.step(b,1./30);
        for(int j=1;j<=8;j++){
            auto m=a;
            for(int w=0;w<4;w++)m.road[w]+=(b.road[w]-a.road[w])*j/8;
            fast.step(m);
        }
        for(int j=0;j<7;j++)assert(std::abs(fast.x.q[j]-slow.x.q[j])<1e-10);
        assert(!memcmp(&slow.x,&replay.x,sizeof(State)));
    }
    auto old=good;u=flat();u.road[2]=NAN;
    assert(!boing_step(&good.s,&good.x,&good.prev,&u,.01,&good.o));
    good.s.wheel[1].tyre.full=-1;
    assert(!boing_step(&good.s,&good.x,&good.prev,&good.prev,.01,&good.o));
    assert(!memcmp(&old.x,&good.x,sizeof(State))&&!memcmp(&old.o,&good.o,sizeof(Output)));
    puts("PASS equilibrium, diagonal bump, settling, braking, cornering, payload, pothole, landing, symmetry, failure, fade, tuning, endurance, time partition, replay, rollback");
    Rig bench;
    auto start=std::chrono::steady_clock::now();
    for(int k=0;k<240000;k++)bench.step(bump((k%480)/240.,true));
    double sec=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
    printf("240000 calls at 240 Hz with road generation and checks   %.3f us/call   state %zu bytes\n",sec/.24,sizeof(State));
}
