#pragma once
#include <cmath>
#include <cstdint>
#include <cstddef>

struct Vertex{float x,y,z,u,v;};
static_assert(sizeof(Vertex)==20 && offsetof(Vertex,u)==12,"Tough probe vertex ABI");
struct Mat { float v[16]{}; };
inline Mat identity(){Mat a; a.v[0]=a.v[5]=a.v[10]=a.v[15]=1;return a;}
inline Mat mul(const Mat&a,const Mat&b){
 Mat c;for(int col=0;col<4;col++)for(int row=0;row<4;row++)
  for(int k=0;k<4;k++)c.v[col*4+row]+=a.v[k*4+row]*b.v[col*4+k];
 return c;
}
inline Mat translate(float x,float y,float z){Mat m=identity();m.v[12]=x;m.v[13]=y;m.v[14]=z;return m;}
inline Mat orbit(float a){
 Mat x=identity(),y=identity();float c=std::cos(a),s=std::sin(a);
 y.v[0]=y.v[10]=c;y.v[2]=-s;y.v[8]=s;
 c=std::cos(a*.41f);s=std::sin(a*.41f);x.v[5]=x.v[10]=c;x.v[6]=s;x.v[9]=-s;
 return mul(x,y);
}
inline Mat perspective(float aspect){
 const float zn=.5f,zf=32.f; Mat m;
 m.v[0]=1.55f/aspect;m.v[5]=1.55f;m.v[10]=(zf+zn)/(zn-zf);m.v[11]=-1;
 m.v[14]=2*zn*zf/(zn-zf);return m;
}
constexpr Vertex verts[]={
 // Cube: six faces, unique UV per corner, CCW from outside.
 {-1,-1, 1,0,0},{ 1,-1, 1,1,0},{ 1, 1, 1,1,1},{-1, 1, 1,0,1},
 { 1,-1,-1,0,0},{-1,-1,-1,1,0},{-1, 1,-1,1,1},{ 1, 1,-1,0,1},
 {-1,-1,-1,0,0},{-1,-1, 1,1,0},{-1, 1, 1,1,1},{-1, 1,-1,0,1},
 { 1,-1, 1,0,0},{ 1,-1,-1,1,0},{ 1, 1,-1,1,1},{ 1, 1, 1,0,1},
 {-1, 1, 1,0,0},{ 1, 1, 1,1,0},{ 1, 1,-1,1,1},{-1, 1,-1,0,1},
 {-1,-1,-1,0,0},{ 1,-1,-1,1,0},{ 1,-1, 1,1,1},{-1,-1, 1,0,1},
 // Crossing at x=0: red nearest on left, green on right.
 {-.9f,-.7f,-.78f,.0625f,.0625f},{.9f,-.7f,.78f,.0625f,.0625f},{0,.9f,0,.0625f,.0625f},
 {-.9f,-.7f,.78f,.0625f,.0625f},{.9f,-.7f,-.78f,.0625f,.0625f},{0,.9f,0,.0625f,.0625f},
 // Slanted checkerboard crossing the near plane. Two vertices are outside it.
 {-.62f,-.32f,-.18f,0,0},{-.62f,-.32f,-4.f,1,0},{-.62f,.42f,-4.f,1,1},{-.62f,.42f,-.18f,0,1},
 // Frontal square for asymmetric texture and distance-only controls.
 {-.52f,-.52f,0,0,0},{.52f,-.52f,0,1,0},{.52f,.52f,0,1,1},{-.52f,.52f,0,0,1},
};
constexpr uint16_t indices[]={
 0,1,2,0,2,3,4,5,6,4,6,7,8,9,10,8,10,11,12,13,14,12,14,15,
 16,17,18,16,18,19,20,21,22,20,22,23,24,25,26,27,28,29,
 30,31,32,30,32,33,34,35,36,34,36,37,
};
enum MeshRange{Cube=0,Red=36,Green=39,Board=42,Square=48};
