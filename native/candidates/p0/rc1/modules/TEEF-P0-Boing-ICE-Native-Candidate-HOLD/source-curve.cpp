#include <algorithm>
#include <cmath>
#include <cstdio>
#include "ice-native.hpp"
int main(){for(double rpm:{0.,200.,900.,3000.,6500.})for(double gas:{0.,.45,1.})for(int j=0;j<721;j++){double a=j*4*Ice::pi/720.;printf("%.17g,%.17g,%.17g,%.17g\n",a,rpm,gas,Ice::combustion(a,rpm*Ice::pi/30.,gas));}}
