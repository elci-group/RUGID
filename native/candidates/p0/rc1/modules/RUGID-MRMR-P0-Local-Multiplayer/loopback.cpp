#include "mrmr.hpp"
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <sstream>
#include <iostream>
#include <iomanip>
#include <cassert>
using namespace rugid::mrmr;
using namespace std;
int main(){
    Server s;
    s.join({{0,0,0,0},{1,0,0,2}});
    for(int i=0;i<100;i++) {
        s.bodies[i]={0,0,0};
        s.advance();
        s.claim(i,{{i,i%2}});
    }
    int tx=socket(AF_INET,SOCK_DGRAM,0);
    assert(tx>=0);
    for(int user:{0,1}){
        int rx=socket(AF_INET,SOCK_DGRAM,0);
        sockaddr_in addr{};
        addr.sin_family=AF_INET;
        addr.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
        socklen_t len=sizeof(addr);
        assert(bind(rx,(sockaddr*)&addr,len)==0);
        assert(getsockname(rx,(sockaddr*)&addr,&len)==0);
        timeval timeout{1,0};
        assert(setsockopt(rx,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof(timeout))==0);
        Replica replica;
        auto sendEvent=[&](size_t seq){
            auto &e=s.log(user).at(seq-1);
            auto &b=e.state;
            ostringstream out;
            out<<setprecision(17)<<seq<<" "<<e.tick<<" "<<e.entity<<" "<<e.kind<<" "
               <<b.zone<<" "<<b.x<<" "<<b.v<<" "<<b.channel<<" "<<b.owner<<" "<<b.revision<<" "<<b.value;
            auto msg=out.str();
            assert(sendto(tx,msg.data(),msg.size(),0,(sockaddr*)&addr,len)==(ssize_t)msg.size());
            char buf[512];
            int n=recv(rx,buf,sizeof(buf),0);
            assert(n>0);
            istringstream in(string(buf,n));
            Event got{};
            auto &v=got.state;
            size_t index;
            assert(in>>index>>got.tick>>got.entity>>got.kind>>v.zone>>v.x>>v.v>>v.channel>>v.owner>>v.revision>>v.value);
            return replica.receive(index,got);
        };
        for(int i=1;i<=100;i++){
            if(i%5==0) continue;
            sendEvent(i);
            if(i%7==0) assert(!sendEvent(i));
        }
        assert(replica.cursor==4);
        while(replica.cursor<100) assert(sendEvent(replica.cursor+1));
        for(auto &[id,b]:s.bodies) assert(replica.latest.at(id).second.owner==b.owner);
        cout<<"PASS UDP localhost user "<<user<<" budget "<<user*2<<", 20 omissions, duplicates, ordered replay, 100 owners consistent\n";
        close(rx);
    }
    close(tx);
}
