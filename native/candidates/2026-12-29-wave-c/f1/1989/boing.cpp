#include "boing.h"
#include <cmath>
#include <algorithm>
namespace {
constexpr double gravity=9.80665;
bool within(double x,double a,double b){return a<=x && x<=b;}
bool valid(Curve c,double limit){
    return within(c.scale,0.001,10) && within(c.half,0,c.full) &&
        within(c.full,0,c.twice) && within(c.twice,0,1e7) &&
        std::max({2*c.half,2*(c.full-c.half),c.twice-c.full})<=limit*c.scale;
}
bool valid(const Setup& s){
    if(!within(s.mass,100,50000)||!within(s.pitch_inertia,50,1e7)||
       !within(s.roll_inertia,25,1e7)||!within(s.height,0,4)||
       !within(s.front,.25,8)||!within(s.rear,.25,8))return false;
    for(int i=0;i<4;i++){
        const auto& w=s.wheel[i];
        if(!within(w.mass,5,1500)||!within(w.ratio,.1,2)||
           !within(s.track[i/2],.5,4)||!within(s.bar[i/2],0,1e6)||
           !within(w.bump,.005,1)||!within(w.droop,.005,1)||
           !within(w.stop,0,1e8)||!within(w.heat_capacity,100,1e6)||
           !within(w.cooling,0,1e4)||!valid(w.spring,3e6)||!valid(w.tyre,1e7)||
           !valid(w.compression,2e5)||!valid(w.rebound,2e5))return false;
    }
    return true;
}
bool valid(const Input& u){
    for(int i=0;i<4;i++)
        if(!within(u.road[i],-20,20)||!within(u.health[i],0,1))return false;
    return within(u.ax,-50,50)&&within(u.ay,-50,50)&&within(u.payload,0,50000);
}
bool valid(const State& x){
    for(int j=0;j<7;j++)
        if(!within(x.q[j],-25,25)||!within(x.v[j],-150,150))return false;
    for(double t:x.heat)if(!within(t,0,1000))return false;
    return std::abs(x.q[1])<.5 && std::abs(x.q[2])<.5;
}
double force(Curve c,double displacement){
    double z=displacement/c.scale;
    if(z<=.5)return 2*z*c.half;
    if(z<=1)return c.half+2*(z-.5)*(c.full-c.half);
    return c.full+(z-1)*(c.twice-c.full);
}
double inverse(Curve c,double load){
    if(load<=c.half)return .5*c.scale*load/c.half;
    if(load<=c.full)return .5*c.scale*(1+(load-c.half)/(c.full-c.half));
    return c.scale*(1+(load-c.full)/(c.twice-c.full));
}
Input mix(const Input& a,const Input& b,double f){
    auto blend=[f](double l,double r){return l+(r-l)*f;};
    Input u{};
    u.ax=blend(a.ax,b.ax); u.ay=blend(a.ay,b.ay); u.payload=blend(a.payload,b.payload);
    for(int i=0;i<4;i++){
        u.road[i]=blend(a.road[i],b.road[i]);
        u.health[i]=blend(a.health[i],b.health[i]);
    }
    return u;
}
struct Rest { double weight[4], sag[4]; };
State rhs(const Setup& s,const Rest& r,const State& x,const Input& u,Output& o){
    State d{};
    for(int j=0;j<7;j++) d.q[j]=x.v[j];
    double M=s.mass+u.payload;
    double net=-M*gravity, pitch=M*u.ax*s.height, roll=M*u.ay*s.height;
    double arm[4],side[4],velocity[4];
    for(int i=0;i<4;i++){
        arm[i]=i<2?s.front:-s.rear;
        side[i]=(i%2?-.5:.5)*s.track[i/2];
        o.travel[i]=x.q[i+3]-x.q[0]-arm[i]*x.q[1]-side[i]*x.q[2];
        velocity[i]=x.v[i+3]-x.v[0]-arm[i]*x.v[1]-side[i]*x.v[2];
    }
    for(int i=0;i<4;i++){
        const Corner& w=s.wheel[i];
        double z=o.travel[i], v=velocity[i]*w.ratio;
        double spring=std::copysign(force(w.spring,std::abs(z)*w.ratio),z);
        double fade=std::clamp(1-.005*(x.heat[i]-45),.35,1.);
        double damper=std::copysign(force(v>=0?w.compression:w.rebound,std::abs(v)),v)
                      *u.health[i]*fade;
        double stop=std::max(0.,z-w.bump)+std::min(0.,z+w.droop);
        double F=r.weight[i]+(spring+damper)*w.ratio+w.stop*stop*std::abs(stop)
                 +s.bar[i/2]*(z-o.travel[i^1]);
        double depth=r.sag[i]+u.road[i]-x.q[i+3];
        double N=force(w.tyre,std::max(0.,depth));
        o.normal[i]=N; o.support[i]=F; o.power[i]=damper*v;
        d.heat[i]=(o.power[i]-w.cooling*x.heat[i])/w.heat_capacity;
        d.v[i+3]=(N-F)/w.mass-gravity;
        net+=F; pitch+=F*arm[i]; roll+=F*side[i];
    }
    d.v[0]=net/M; d.v[1]=pitch/s.pitch_inertia; d.v[2]=roll/s.roll_inertia;
    for(int j=0;j<7;j++)o.acceleration[j]=d.v[j];
    return d;
}
State rhs_aero(const Setup& s,const Rest& r,const State& x,const Input& u,Output& o,double fa,double ra){
    State d{};
    for(int j=0;j<7;j++) d.q[j]=x.v[j];
    double M=s.mass+u.payload;
    double net=-M*gravity, pitch=M*u.ax*s.height, roll=M*u.ay*s.height;
    // Pure body external load; not payload or inertial mass.
    net-=fa+ra;pitch-=fa*s.front-ra*s.rear;
    double arm[4],side[4],velocity[4];
    for(int i=0;i<4;i++){
        arm[i]=i<2?s.front:-s.rear;
        side[i]=(i%2?-.5:.5)*s.track[i/2];
        o.travel[i]=x.q[i+3]-x.q[0]-arm[i]*x.q[1]-side[i]*x.q[2];
        velocity[i]=x.v[i+3]-x.v[0]-arm[i]*x.v[1]-side[i]*x.v[2];
    }
    for(int i=0;i<4;i++){
        const Corner& w=s.wheel[i];
        double z=o.travel[i], v=velocity[i]*w.ratio;
        double spring=std::copysign(force(w.spring,std::abs(z)*w.ratio),z);
        double fade=std::clamp(1-.005*(x.heat[i]-45),.35,1.);
        double damper=std::copysign(force(v>=0?w.compression:w.rebound,std::abs(v)),v)
                      *u.health[i]*fade;
        double stop=std::max(0.,z-w.bump)+std::min(0.,z+w.droop);
        double F=r.weight[i]+(spring+damper)*w.ratio+w.stop*stop*std::abs(stop)
                 +s.bar[i/2]*(z-o.travel[i^1]);
        double depth=r.sag[i]+u.road[i]-x.q[i+3];
        double N=force(w.tyre,std::max(0.,depth));
        o.normal[i]=N; o.support[i]=F; o.power[i]=damper*v;
        d.heat[i]=(o.power[i]-w.cooling*x.heat[i])/w.heat_capacity;
        d.v[i+3]=(N-F)/w.mass-gravity;
        net+=F; pitch+=F*arm[i]; roll+=F*side[i];
    }
    d.v[0]=net/M; d.v[1]=pitch/s.pitch_inertia; d.v[2]=roll/s.roll_inertia;
    for(int j=0;j<7;j++)o.acceleration[j]=d.v[j];
    return d;
}
State add(State x,const State& d,double h){
    for(int j=0;j<7;j++){ x.q[j]+=h*d.q[j]; x.v[j]+=h*d.v[j]; }
    for(int i=0;i<4;i++)x.heat[i]+=h*d.heat[i];
    return x;
}
}
int boing_step(const Setup* cfg,State* state,const Input* a,const Input* b,double dt,Output* result){
    if(!cfg||!state||!a||!b||!result||!within(dt,1e-8,.1)||
       !valid(*cfg)||!valid(*a)||!valid(*b)||!valid(*state))return 0;
    const Setup& s=*cfg;
    Rest r{};
    for(int i=0;i<4;i++){
        r.weight[i]=.5*s.mass*gravity*(i<2?s.rear:s.front)/(s.front+s.rear);
        auto w=s.wheel[i];
        double load=r.weight[i]+w.mass*gravity;
        if(w.tyre.twice<load)return 0;
        r.sag[i]=inverse(w.tyre,load);
    }
    State x=*state;
    Output o{};
    int n=int(std::ceil(dt*960));
    double h=dt/n;
    for(int j=0;j<n;j++){
        auto mid=mix(*a,*b,(j+.5)/n);
        auto k1=rhs(s,r,x,mix(*a,*b,double(j)/n),o);
        auto k2=rhs(s,r,add(x,k1,h*.5),mid,o);
        auto k3=rhs(s,r,add(x,k2,h*.5),mid,o);
        auto k4=rhs(s,r,add(x,k3,h),mix(*a,*b,double(j+1)/n),o);
        x=add(add(add(add(x,k1,h/6),k2,h/3),k3,h/3),k4,h/6);
        if(!valid(x))return 0;
    }
    rhs(s,r,x,*b,o);
    *state=x; *result=o;
    return 1;
}
int boing_step_aero(const Setup* cfg,State* state,const Input* a,const Input* b,double dt,Output* result,double fa0,double ra0,double fa1,double ra1){
    if(!within(fa0,0,50000)||!within(ra0,0,50000)||!within(fa1,0,50000)||!within(ra1,0,50000))return 0;
    if(fa0==0&&ra0==0&&fa1==0&&ra1==0)return boing_step(cfg,state,a,b,dt,result);
    if(!cfg||!state||!a||!b||!result||!within(dt,1e-8,.1)||
       !valid(*cfg)||!valid(*a)||!valid(*b)||!valid(*state))return 0;
    const Setup& s=*cfg;
    Rest r{};
    for(int i=0;i<4;i++){
        r.weight[i]=.5*s.mass*gravity*(i<2?s.rear:s.front)/(s.front+s.rear);
        auto w=s.wheel[i];
        double load=r.weight[i]+w.mass*gravity;
        if(w.tyre.twice<load)return 0;
        r.sag[i]=inverse(w.tyre,load);
    }
    State x=*state;
    Output o{};
    int n=int(std::ceil(dt*960));
    double h=dt/n;
    for(int j=0;j<n;j++){
        auto mid=mix(*a,*b,(j+.5)/n);
        auto fa=[&](double v){return fa0+(fa1-fa0)*v;};auto ra=[&](double v){return ra0+(ra1-ra0)*v;};
        auto k1=rhs_aero(s,r,x,mix(*a,*b,double(j)/n),o,fa(double(j)/n),ra(double(j)/n));
        auto k2=rhs_aero(s,r,add(x,k1,h*.5),mid,o,fa((j+.5)/n),ra((j+.5)/n));
        auto k3=rhs_aero(s,r,add(x,k2,h*.5),mid,o,fa((j+.5)/n),ra((j+.5)/n));
        auto k4=rhs_aero(s,r,add(x,k3,h),mix(*a,*b,double(j+1)/n),o,fa(double(j+1)/n),ra(double(j+1)/n));
        x=add(add(add(add(x,k1,h/6),k2,h/3),k3,h/3),k4,h/6);
        if(!valid(x))return 0;
    }
    rhs_aero(s,r,x,*b,o,fa1,ra1);
    *state=x; *result=o;
    return 1;
}
int boing_preset(unsigned id, Setup* config){
    struct Row {double mass, wheel, base, track, height, rate, damping, tyre, travel, bar;};
    static constexpr Row rows[]={
        {1350,42,2.72,1.58,.52,26000,1900,210000,.095,8000},
        {1380,40,2.67,1.63,.46,44000,2850,255000,.075,16500},
        {2240,68,3.45,1.78,.8,54000,3700,380000,.13,15000},
        {1980,72,2.88,1.75,.78,33000,2900,260000,.19,5500},
        {10300,270,5.9,2.1,1.25,160000,13000,1150000,.15,45000},
        {1120,32,2.6,1.68,.34,85000,4200,310000,.045,29000}};
    if(!config||id>=6)return 0;
    auto p=rows[id];
    Setup s{};
    s.mass=p.mass; s.height=p.height; s.front=.46*p.base; s.rear=.54*p.base;
    s.pitch_inertia=p.mass*.21*p.base*p.base;
    s.roll_inertia=p.mass*.18*p.track*p.track;
    for(int i=0;i<4;i++){
        s.track[i/2]=p.track; s.bar[i/2]=p.bar;
        double k=p.rate*(i<2?1.06:.94), c=p.damping, t=p.tyre;
        s.wheel[i]={{.08,.04*k,.084*k,.20*k},{.5,.19*c,.32*c,.48*c},
                    {.5,.32*c,.54*c,.85*c},{.04,.02*t,.04*t,.088*t},
                    p.wheel,1,p.travel,p.travel*1.15,100*k,40*p.wheel,.4*p.wheel};
    }
    *config=s; return 1;
}
