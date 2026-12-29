#include "astral_ephemeris.hpp"
#include "astral-native.hpp"
#include <iostream>
int main(){astral::Ephemeris e;std::cout<<e.load("astral-de441-2024-2032.bin")<<'\n';for(int h=0;h<24;h++){auto o=astral::observe(e,1798416000+h*3600,51.5476,-.0754,22);std::cout<<h<<' '<<o.valid<<' '<<atan2(o.moon.enu.x,o.moon.enu.y)/astral_native::Rad<<' '<<asin(o.moon.enu.z)/astral_native::Rad<<' '<<asin(o.sun.enu.z)/astral_native::Rad<<' '<<o.lunarIlluminatedFraction<<'\n';}astral_native::Catalogue c;std::cout<<c.load("stars.csv")<<' '<<c.stars.size()<<'\n';}
