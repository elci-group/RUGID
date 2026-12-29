#pragma once
#include <cstdint>
#include <cstdlib>
#include <cstring>
namespace mustang_front {
inline bool enabled(){const char* p=std::getenv("TEEF_MUSTANG_FRONT_LENS");return p&&std::strcmp(p,"1")==0;}
inline bool contains(uint32_t i){return (16187<=i&&i<16203)||(16235<=i&&i<16347)||(16395<=i&&i<16419);}
template<class T>bool validate(const T& faces,uint32_t crc){
 if(crc!=719715788u||faces.size()!=16927)return false;
 unsigned f[2]{},b[2]{},c=0;
 for(uint32_t i=0;i<faces.size();i++){
 const auto&t=faces[i];
 if(contains(i)){if(t.role!=86||t.wheel!=0||(t.lamp!=2&&t.lamp!=3))return false;++f[t.lamp-2];}
 if(i>=16419&&(t.lamp==2||t.lamp==3)){if(t.role!=86||t.wheel!=0)return false;++b[t.lamp-2];}
 if(t.role==79){if(i<9243||i>=9317||t.lamp||t.wheel)return false;++c;}
 }
 return f[0]==76&&f[1]==76&&b[0]==148&&b[1]==148&&c==74;
}
}
