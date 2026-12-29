#include "wakefield.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
using namespace rugid::wakefield;
int main(){Grid g(48,40,.30,-7.2,-6),control(48,40,.30,-7.2,-6);
 for(unsigned z=0;z<40;z++)for(unsigned x=0;x<48;x++){auto &a=g.at(x,z),&b=control.at(x,z);a.b=.002*std::sin(x*.14)*std::cos(z*.09);a.h=.015-a.b;b=a;}
 double v0=g.waterVolume(),rain=0, gas0=0;
 assert(g.addGas(-2,0,.3,.7)&&control.addGas(-2,0,.3,.7));gas0=g.gasMass();
 for(int n=0;n<240;n++){double x=-4.+n*.03;g.clearObjects();if(n<130)assert(g.addObject({123,x,0,3.6,0,.65,.012,6,3}));double volume=.000017;rain+=volume;assert(g.addRain(1.2,-2.5,volume,.4)&&control.addRain(1.2,-2.5,volume,.4));assert(g.step(1./120)&&control.step(1./120));}
 assert(fabs(g.waterVolume()-v0-rain)<2e-10);assert(fabs(g.gasMass()-gas0)<2e-10);
 double diff=0;int affected=0;for(unsigned z=0;z<40;z++)for(unsigned x=0;x<48;x++){double d=fabs(g.at(x,z).h-control.at(x,z).h);diff=std::max(diff,d);affected+=d>.000001;}
 auto bytes=g.checkpoint();Grid restored(48,40,.30,-7.2,-6);assert(restored.restore(bytes));assert(restored.checkpoint()==bytes);assert(g.step(1./120)&&restored.step(1./120));assert(g.checkpoint()==restored.checkpoint());assert(diff>1e-5&&affected>0);printf("parent fixture volume residual %.12g gas residual %.12g wake residual %.6g m cells %d; exact reload+tick\n",g.waterVolume()-v0-rain,g.gasMass()-gas0,diff,affected);}
