#include "arena.hpp"
#include <cassert>
#include <iostream>
int main(){
 Arena a;for(int n=0;n<60;n++)a.tickScore(false);assert(a.pressure==4);for(int c:a.sources)assert(c==1);
 a.begin();a.begin();assert(a.credits==5&&a.active==1&&a.spent==1);
 a.deniedSerial=1;assert(a.tickScore(true));assert(a.rejected==1&&a.accepted==0&&a.pressure==5);
 a.begin();assert(a.tickScore(true)&&a.accepted==1&&a.pressure==0);
 for(int k=0;k<4;k++){a.begin();a.tickScore(true);}assert(a.credits==0&&a.spent==6);a.begin();assert(a.active==0&&a.spent==6);
 Arena b;while(!b.lost)b.tickScore(false);assert(b.tick==316&&b.pressure==22);std::cout<<"score, resource, rejection, no duplicate spend, loss guards passed\n";
}
