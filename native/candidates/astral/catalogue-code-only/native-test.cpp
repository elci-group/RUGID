#include "classifier.hpp"
#include <cassert>
#include <iostream>
#include <limits>
#include <set>
using namespace astral_catalogue;
int main(){
 Constellations c;assert(c.load("constellation-boundaries.csv"));
 std::ifstream f("classifier-fixtures.tsv");double ra,de;std::string expected;unsigned n=0;std::set<std::string> names;
 while(f>>ra>>de>>expected){auto x=c.classify(ra,de);if(x!=expected){std::cerr<<ra<<" "<<de<<" "<<expected<<" got "<<x<<"\n";return 2;}assert(c.classify(ra+24.,de)==x);assert(c.classify(ra-24.,de)==x);names.insert(x);n++;}
 assert(n>1000&&names.size()==88);
 assert(c.classify(0,0)==c.classify(24,0)&&c.classify(0,0)==c.classify(-24,0));
 for(double r:{0.,1.,6.,12.,23.999999,24.,-24.,360.}){assert(c.classify(r,90)=="UMi");assert(c.classify(r,-90)=="Oct");}
 assert(c.classify(15.6,10)=="Ser"&&c.classify(18,-7)=="Ser"&&c.classify(16.9,0)=="Oph");
 assert(c.classify(0,91).empty()&&c.classify(1,-91).empty()&&c.classify(std::numeric_limits<double>::quiet_NaN(),0).empty());
 std::cout<<"fixture_rows "<<n<<" all_88 "<<names.size()<<" point+RA_wrap_checks "<<n*3<<" plus poles and invalid coordinate cases\n";
}
