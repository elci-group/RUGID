#include <render.hpp>
#include <human-render.hpp>
#include <cassert>
#include <cstdio>
void Frame::lensBand(int,int){}
int main(){assert(teef_human::load());auto&c=teef_human::shoeCache();for(int l=0;l<3;l++){double low=1e6,high=-1e6;int num=0,missing=0;
for(int i=0;i<10;i++)for(int si=0;si<2;si++){auto&p=teef_human::population[i];int j=1+21*si,k=p.seg[j].a.x<0?0:1;teef_human::ShoeSupport s;s.build(p.lod[l],teef_human::auditShoe[i][l][k],p.seg[j+5].a);if(s.hull.empty()){missing++;continue;}
for(int f=-45;f<=74;f++){double theta=f/100.,gap=c.sol[i][k].eval(theta).height-s.eval(theta).height;low=std::min(low,gap);high=std::max(high,gap);num++;}}
printf("lod %d tests %d empty %d supportHeightDifference %.9g %.9g m\n",l,num,missing,low,high);}}
