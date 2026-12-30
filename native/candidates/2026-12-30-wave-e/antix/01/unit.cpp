#include "antix.hpp"
#include <cassert>
#include <iostream>
using namespace antix;
int main(){
 int calls=0;
 auto f=[&](int j,int n){calls++;return Estimate{j,n,Status::Feasible,1,0,1.,2.,3.};};
 auto a=estimate(1,{11,7,false},f);assert(a.used==10&&a.preference==0&&calls==2&&valid(a.rp[0],1)&&!valid(a.rp[0],2));
 auto b=estimate(1,{11,7,false},f,true);assert(b.preference==a.preference&&b.used==a.used);
 auto u=estimate(2,{2400,1200,true},f);assert(u.used==0&&u.delegated&&calls==4&&u.rp[0].status==Status::Unknown);
 auto h=estimate(3,{20,1200,false},[](int j,int n){return Estimate{j,n,Status::Horizon,1,0,1.,2.,3.};});assert(h.used==20&&!h.preference);
 int rejected=0;for(auto l:{Limits{-1,2,false},Limits{2401,2,false},Limits{10,0,false},Limits{10,1201,false}})try{estimate(1,l,f);}catch(std::invalid_argument&){rejected++;}assert(rejected==4);
 try{estimate(1,{20,30,false},[](int j,int n){return Estimate{j,n+1,Status::Feasible};});assert(false);}catch(std::logic_error&){rejected++;}
 try{estimate(1,{20,30,false},[](int j,int n){return Estimate{j,n,Status::Feasible,0,0,NAN,0.,0.};});assert(false);}catch(std::logic_error&){rejected++;}
 try{estimate(0,{20,30,false},f);assert(false);}catch(std::invalid_argument&){rejected++;}
 std::cout<<"budget, stable tie break, freshness, urgency, horizon: pass; "<<rejected<<" malformed inputs rejected\n";
}
