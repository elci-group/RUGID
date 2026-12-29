#pragma once
#include <unordered_map>
#include <algorithm>
#include <cstdint>
#include <map>
#include <vector>
#include <set>
#include <stdexcept>
#include <tuple>
#include <cmath>
#include <string>

namespace rugid::mrmr {
using namespace std;
using Tick = int64_t;
enum Channel { Matter=1, Light=2, Sound=4, Fluid=8, All=15 };
struct Body {
    int zone;
    double x, v; // metres and metres per tick
    int channel=Matter;
    int owner=-1;
    int revision=0;
    double value=0; // field sample in application units
};
struct Portal { int a,b,mask; double x,strength; };
struct Observer { int id, zone; double x; int budget; };
struct Update { int observer, entity; Tick tick; Body state; bool urgent; };
struct Event { Tick tick; int entity; string kind; Body state; };
struct AdaptiveBudget {
    // Bound total tick records; near/threat invariants are not weakened.
    // All urgent records remain explicit even if they alone exceed the cap.
    int global=0, extraPerObserver=0;
};
struct ObserverBudgetReport {
    int observer=0, hard=0, normal=0, base=0, extra=0;
    size_t deferred=0, overdue=0;
    Tick oldestDebt=0;
};
struct Batch {
    vector<Update> updates;
    size_t inspected=0, deferred=0, overdue=0, criticalExcess=0;
    size_t adaptiveGranted=0, globalHardExcess=0;
    Tick oldestDebt=0;
    vector<ObserverBudgetReport> observerBudget;
};
struct Replica {
    size_t cursor=0;
    map<int,pair<Tick,Body>> latest;
    void apply(int id, Tick tick, Body b) {
        auto it=latest.find(id);
        if(it==latest.end() || tie(tick,b.revision)>tie(it->second.first,it->second.second.revision))
            latest[id]={tick,b};
    }
    // Per-observer contiguous sequence, caller retries gaps.
    bool receive(size_t sequence,const Event& event) {
        if(sequence!=cursor+1) return false;
        apply(event.entity,event.tick,event.state);
        ++cursor;
        return true;
    }
};
class Server {
    struct Cache { Tick last; int revision; Tick due; };
    map<int,unordered_map<int,Cache>> sent;
    map<int,vector<Event>> streams;
    map<int,set<int>> warned;
    map<int,int> previousZone;
    vector<Observer> users;
    map<int,vector<int>> adjacency;
    size_t adaptiveCursor=0;
    void commit(int id,string kind,set<int> zones,int actor=-1) {
        auto &b=bodies.at(id);
        ++b.revision;
        for(auto &o:users)
            if(zones.count(o.zone)||o.id==actor||warned[id].count(o.id))
                streams[o.id].push_back({now,id,kind,b});
    }
public:
    Tick now=0;
    map<int,Body> bodies;
    vector<Portal> gates;
    void join(vector<Observer> next) {
        set<int> ids;
        for(auto &o:next) {
            if(!ids.insert(o.id).second||o.budget<0||!isfinite(o.x))
                throw invalid_argument("observer");
            if(!previousZone.count(o.id)||previousZone[o.id]!=o.zone)
                sent.erase(o.id);
            previousZone[o.id]=o.zone;
        }
        for(auto &o:users) if(!ids.count(o.id)) sent.erase(o.id);
        users=move(next);
    }
    const vector<Event>& log(int user) const {
        static const vector<Event> empty;
        return streams.count(user)?streams.at(user):empty;
    }
    // Transfer event ownership to bounded session journal; prevents duplicate unbounded core log.
    vector<Event> drainEvents(int user) { vector<Event> out; out.swap(streams[user]); return out; }
    // An ordered transport must acknowledge the full snapshot before seeding
    // deadlines. Reject any future tick and never overwrite newer emissions.
    bool acknowledgeBaseline(int user, Tick tick, const vector<pair<int,int>>& revisions) {
        if(tick<0||tick>now) return false;
        auto &cache=sent[user];
        for(auto [id,revision]:revisions) {
            auto b=bodies.find(id); if(b==bodies.end()||b->second.revision!=revision) continue;
            auto it=cache.find(id); if(it==cache.end()||it->second.last<tick) cache[id]={tick,revision,INT64_MAX};
        }
        return true;
    }
    // Trusted, gameplay-validated requests from one simulation tick.
    void claim(int id,vector<pair<int,int>> requests) {
        auto &b=bodies.at(id);
        if(b.owner!=-1) return;
        sort(requests.begin(),requests.end()); // server order, then player ID
        for(auto [order,user]:requests)
            for(auto &o:users)
                if(o.id==user && o.zone==b.zone && abs(o.x-b.x)<=1.5) {
                    b.owner=user;
                    commit(id,"claim",{b.zone},user);
                    return;
                }
    }
    // Linear sweep against the first barrier. At most one crossing per tick.
    void advance() {
        ++now;
        warned.clear();
        adjacency.clear();
        for(int i=0;i<(int)gates.size();++i) {
            adjacency[gates[i].a].push_back(i);
            adjacency[gates[i].b].push_back(i);
        }
        for(auto &[id,b]:bodies) {
            if(b.v==0) continue;
            int first=-1;
            double eta=1e30;
            for(int i:adjacency[b.zone]) {
                double t=(gates[i].x-b.x)/b.v;
                if(t>0 && t<eta) { first=i; eta=t; }
            }
            if(first>=0 && eta<=3) {
                auto &p=gates[first];
                int src=b.zone, dst=p.a==src?p.b:p.a;
                bool open=p.mask&b.channel;
                bool breach=!open && b.channel==Matter && b.v*b.v>=p.strength;
                if(open||breach)
                    for(auto &o:users) if(o.zone==dst) warned[id].insert(o.id);
                if(eta<=1) {
                    if(open||breach) {
                        if(breach) p.mask=All;
                        b.zone=dst;
                        b.x+=b.v;
                        commit(id,breach?"breach":"cross",{src,dst});
                    } else {
                        b.x=p.x;
                        b.v=0;
                        commit(id,"stop",{src});
                    }
                    warned.erase(id);
                    continue;
                }
            }
            b.x+=b.v;
        }
    }
    Batch schedule(const AdaptiveBudget* policy=nullptr) {
        if(policy&&(policy->global<0||policy->extraPerObserver<0||policy->extraPerObserver>10000||policy->global>1000000))
            throw invalid_argument("adaptive budget");
        Batch result;
        map<int,vector<pair<int,const Body*>>> local;
        map<int,vector<int>> alerts;
        for(auto &[id,b]:bodies) local[b.zone].emplace_back(id,&b);
        for(auto &[id,targets]:warned) for(int u:targets) alerts[u].push_back(id);
        struct Work { Observer o; vector<tuple<Tick,int>> queue; int hard=0,normal=0; size_t cursor=0; };
        vector<Work> work;
        size_t allHard=0;
        for(auto &o:users) {
            auto &cache=sent[o.id];
            vector<tuple<Tick,int>> queue;
            int hard=0;
            auto emit=[&](int id,bool urgent) {
                auto &b=bodies.at(id);
                result.updates.push_back({o.id,id,now,b,urgent});
                cache[id]={now,b.revision,INT64_MAX};
            };
            auto visit=[&](int id,const Body& b,bool threat) {
                ++result.inspected;
                double d=abs(b.x-o.x);
                bool near=b.channel==Matter && (d<=2 || ((o.x-b.x)*b.v>0 && d<=2+3*abs(b.v)));
                if(threat||near) { ++hard; emit(id,true); return; }
                int horizon=d<10?3:d<40?12:60;
                auto it=cache.find(id);
                Tick deadline=it==cache.end()?now:it->second.last+horizon;
                if(it!=cache.end()&&it->second.revision!=b.revision)
                    deadline=min(now,deadline);
                if(deadline<=now) {
                    auto &entry=cache.try_emplace(id,Cache{now,-1,now}).first->second;
                    entry.due=min(deadline,entry.due);
                    queue.emplace_back(entry.due,id);
                }
            };
            // Propagate each channel independently along all connected paths.
            map<int,int> reach{{o.zone,All}};
            vector<int> todo{o.zone};
            while(!todo.empty()) {
                int z=todo.back(); todo.pop_back();
                for(int i:adjacency[z]) {
                    auto &p=gates[i];
                    int other=z==p.a?p.b:p.a;
                    int extra=reach[z]&p.mask&~reach[other];
                    if(extra) { reach[other]|=extra; todo.push_back(other); }
                }
            }
            auto &urgent=alerts[o.id];
            for(auto [z,mask]:reach) if(mask)
                for(auto [id,body]:local[z]) if(mask&body->channel)
                    visit(id,*body,binary_search(urgent.begin(),urgent.end(),id));
            for(int id:urgent) if(!(reach[bodies.at(id).zone]&bodies.at(id).channel))
                visit(id,bodies.at(id),true);
            result.criticalExcess+=max(0,hard-o.budget);
            if(policy) {
                sort(queue.begin(),queue.end());
                allHard+=hard;
                work.push_back({o,move(queue),hard,0,0});
                continue;
            }
            int left=max(0,o.budget-hard);
            if(left<(int)queue.size()) nth_element(queue.begin(),queue.begin()+left,queue.end());
            sort(queue.begin(),queue.begin()+min(left,(int)queue.size()));
            for(auto [deadline,id]:queue) {
                if(left>0) { emit(id,false); --left; }
                else { ++result.deferred; result.overdue+=deadline<now; }
            }
        }
        if(policy) {
            // Deterministic global allocation. Base service is soft, not a
            // guarantee when hard commitments alone consume global capacity.
            // Across observers use earliest outstanding deadline and rotate
            // ties after every normal grant. Hard commitments are never dropped.
            sort(work.begin(),work.end(),[](const Work&a,const Work&b){return a.o.id<b.o.id;});
            int slots=allHard>=size_t(policy->global)?0:int(size_t(policy->global)-allHard);
            result.globalHardExcess=allHard>size_t(policy->global)?allHard-size_t(policy->global):0;
            const size_t n=work.size();
            size_t start=n?adaptiveCursor%n:0;
            auto allocate=[&](bool extra){
                while(slots>0) {
                    size_t pick=n;
                    Tick earliest=INT64_MAX;
                    for(size_t off=0;off<n;off++){
                        size_t i=(start+off)%n;auto&w=work[i];
                        int cap=extra?int(min<int64_t>(1000000,int64_t(w.o.budget)+policy->extraPerObserver)):w.o.budget;
                        if(w.cursor>=w.queue.size()||w.hard+w.normal>=cap)continue;
                        Tick due=get<0>(w.queue[w.cursor]);
                        if(pick==n||due<earliest){pick=i;earliest=due;}
                    }
                    if(pick==n)break;
                    auto&w=work[pick];auto [deadline,id]=w.queue[w.cursor++];
                    auto&b=bodies.at(id);
                    result.updates.push_back({w.o.id,id,now,b,false});
                    sent[w.o.id][id]={now,b.revision,INT64_MAX};
                    ++w.normal;--slots;start=(pick+1)%n;adaptiveCursor=start;
                }
            };
            allocate(false);allocate(true);
            for(auto&w:work){
                ObserverBudgetReport r{w.o.id,w.hard,w.normal,w.o.budget,
                    max(0,w.hard+w.normal-max(w.hard,w.o.budget))};
                result.adaptiveGranted+=r.extra;
                for(size_t i=w.cursor;i<w.queue.size();i++){
                    Tick due=get<0>(w.queue[i]);++r.deferred;r.overdue+=due<now;
                    r.oldestDebt=max(r.oldestDebt,now-due);
                }
                result.deferred+=r.deferred;result.overdue+=r.overdue;
                result.oldestDebt=max(result.oldestDebt,r.oldestDebt);
                result.observerBudget.push_back(r);
            }
        }
        return result;
    }
};
}
