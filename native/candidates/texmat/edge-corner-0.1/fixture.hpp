#pragma once
#include "texmat-edge.hpp"
namespace texmat_edges {
inline Mesh brickWall(bool bevel){
 Mesh m;unsigned id=1;
 // Modular source fixture, not surveyed actual building. 215 x 65mm brick,
 // 10mm designed joints; two courses with staggered visible halves.
 for(int row=0;row<2;row++){
  double y=.0325+row*.075;
  if(row==0)for(int i=0;i<2;i++)append(m,prism({{-.1125+.225*i,y,0},{.1075,.0325,.051},brick,id++,121,uint32_t(row)},bevel));
  else{
   append(m,prism({{-.16875,y,0},{.05125,.0325,.051},brick,id++,121,uint32_t(row)},bevel));
   append(m,prism({{0,y,0},{.1075,.0325,.051},brick,id++,121,uint32_t(row)},bevel));
   append(m,prism({{.16875,y,0},{.05125,.0325,.051},brick,id++,121,uint32_t(row)},bevel));
  }
  for(double x:row==0?std::vector<double>{0}:std::vector<double>{-.1125,.1125})
   append(m,prism({{x,y,-.0015},{.0049,.0324,.0465},mortar,id++,121,uint32_t(row)},bevel));
 }
 // recessed 6mm mortar joint face, non-overlap bounds preserved.
 append(m,prism({{0,.070, -.0015},{.2199,.0049,.0465},mortar,id++,121,0},bevel));
 // Matte non-contact reflector behind/below for actual one-bounce ray visibility.
 append(m,prism({{0,-.026,-.012},{.36,.006,.20},reflector,id++,11,0},false));
 return m;
}
inline Mesh metal(bool bevel){
 Mesh m;append(m,prism({{0,.055,0},{.1075,.055,.051},steel,1,22,0},bevel));
 append(m,prism({{0,-.026,-.012},{.20,.006,.16},reflector,2,11,0},false));return m;
}
}
