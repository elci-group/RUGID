#include "mrmr.hpp"
#include <cassert>
#include <iostream>
using namespace rugid::mrmr;
int main() {
    Server s;
    vector<Observer> users;
    for(int i=0;i<1000;i++) {
        users.push_back({i,0,0,12});
        s.bodies[i]={0,0,0};
    }
    s.join(users);
    s.advance();
    auto batch=s.schedule();
    assert(batch.updates.size()==1000000 && batch.criticalExcess==988000);
    for(auto &u:batch.updates) assert(u.urgent);
    cout<<"PASS co-located stress, 1000000 urgent updates, excess 988000, no urgent drops\n";
}
