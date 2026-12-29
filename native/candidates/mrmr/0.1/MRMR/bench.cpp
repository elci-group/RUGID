#include "mrmr.hpp"
#include <chrono>
#include <iostream>
using namespace rugid::mrmr;
using namespace std;
void run(int n,int per){
    Server s;
    vector<Observer> users;
    for(int i=0;i<n;i++){
        double x=(i%per)*.65;
        users.push_back({i,i/per,x,12});
        s.bodies[i]={i/per,x,.001};
    }
    s.join(users);
    vector<double> ms;
    size_t count=0,late=0,extra=0,inspected=0;
    for(int t=0;t<65;t++){
        auto begin=chrono::steady_clock::now();
        s.advance();
        auto b=s.schedule();
        double dt=chrono::duration<double,milli>(chrono::steady_clock::now()-begin).count();
        if(t>=5){
            ms.push_back(dt);
            count+=b.updates.size(); late+=b.overdue; extra+=b.criticalExcess;
            inspected+=b.inspected;
        }
    }
    sort(ms.begin(),ms.end());
    cout<<n<<","<<per<<","<<inspected/60<<","<<count/60<<","<<late/60<<","<<extra/60<<","<<ms[29]<<","<<ms[56]<<","<<ms.back()<<endl;
}
int main(){
    cout<<"observers,per_zone,checks_tick,updates_tick,late_deferred_tick,hard_excess_tick,p50_ms,p95_ms,max_ms\n";
    run(1000,25); run(10000,25); run(1000,1000);
}
