#include "boing.h"
#include <cstdio>
#include <cmath>
int main(){
    for(unsigned id=0;id<6;id++)for(int scenario=0;scenario<4;scenario++){
        Setup s{}; State x{}; Output o{};
        if(!boing_preset(id,&s))return 1;
        Input prev={{},0,0,0,{1,1,1,1}};
        for(int j=0;j<=720;j++){
            double t=j/240.;
            Input u={{},0,0,0,{1,1,1,1}};
            if(scenario==0||scenario==3){
                for(int i=0;i<4;i++){
                    double f=(t-.25-.30*(i/2)-.09*(i%2))/.17;
                    if(f>0&&f<1)u.road[i]=.035*(1-std::cos(6.283185307179586*f));
                }
                if(scenario==3)u.health[0]=0;
            }else if(scenario==1){
                if(t>.25&&t<.46)u.road[0]=-.06*std::pow(std::sin((t-.25)*3.141592654/.21),2);
            }else if(t>.25&&t<1.75)u.ax=-6;
            if(!boing_step(&s,&x,&prev,&u,1./240,&o))return 2;
            prev=u;
            if(j%2==0){
                printf("%.3f %.3f %.3f",1000*x.q[0],57.29578*x.q[1],57.29578*x.q[2]);
                for(double n:o.normal)printf(" %.1f",n);
                for(double z:o.travel)printf(" %.2f",z*1000);
                puts("");
            }
        }
    }
}
