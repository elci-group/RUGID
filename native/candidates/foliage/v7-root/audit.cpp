#include "render-leaf.hpp"
#include "canonical-build.hpp"
#include "build-site.hpp"
#include <cassert>
#include <iomanip>
static V vu(T::Vec3 p){return{p.x*1e-6f,p.y*1e-6f,p.z*1e-6f};}
#include "root-support.hpp"
int main(int argc,char**argv){assert(argc==2);
 FoliageShadow a,b;V sun{250,1250,-190},center{0,0,0};a.init(center,sun);b.init(center,sun);
 // Splat exactly in center of texel and one depth cell, no rounding ambiguity.
 V p=a.origin+a.u*(59.5f*a.q)+a.v*(58.5f*a.q)+a.light*(20.5f*a.dz);
 a.splat(p,a.q*a.q,1,true);b.splat(p,a.q*a.q,1,true);
 float front=a.query(p+a.light*.8f);assert(front==1);a.finish();b.finish();assert(a.tau==b.tau);
 float behind=a.query(p-a.light*.8f),above=a.query(p+a.light*.8f),own=a.query(p);
 assert(fabsf(behind-std::exp(-1.f))<.0001f&&above==1&&own==1);
 std::cout<<"shadow unit Beer-Lambert transmitted="<<behind<<" expected="<<std::exp(-1.f)<<" own="<<own<<" sun_side="<<above<<" deterministic="<<(a.tau==b.tau)<<" bytes="<<a.bytes()<<"\n";
 auto g=buildSite();RootSupport r;r.load(argv[1]);uint64_t checks=0,joins=0,contained=0,baseVerts=0,shellTris=0;float attach=0,minParent=1e9,maxChild=0,maxRatio=0,minArea=1e9,maxTransition=0,groundGap=0;
 for(auto&t:g.canonical){auto bs=C::branches(t);V anchor;for(auto&n:chosen)if(n.id==t.tree_id)anchor={n.x,n.y,n.z};
  auto& root=bs[0];std::vector<V> prev,next;uint16_t ts[]={0,12,30,60,100,180,300,480,750,1150,1700,2500,3600,5000,7000,9500,16000,28000,40000,50000,65535};
  for(auto at:ts){
   next.clear();for(unsigned i=0;i<=128;i++){auto v=r.ring(root,t,anchor,at,i,128,0);next.push_back(v);assert(std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z));checks++;if(at==0){baseVerts++;groundGap=std::max(groundGap,fabsf(v.y-r.ground(v.x,v.z,anchor.y)+.012f));}}
   assert((next.front()-next.back()).length()<1e-6f);
   if(at<=7000){auto orient=[](V a,V b,V c){return (b.x-a.x)*(c.z-a.z)-(b.z-a.z)*(c.x-a.x);};
    for(unsigned j=0;j<128;j++)for(unsigned k=j+2;k<128;k++){if(j==0&&k==127)continue;
     V a=next[j],b=next[j+1],c=next[k],d=next[k+1];float ab1=orient(a,b,c),ab2=orient(a,b,d),cd1=orient(c,d,a),cd2=orient(c,d,b);assert(!(ab1*ab2<-1e-16f&&cd1*cd2<-1e-16f));}
   }
   if(!prev.empty())for(unsigned i=0;i<128;i++){float a=cross(prev[i+1]-prev[i],next[i+1]-prev[i]).length()*.5f,b=cross(next[i+1]-prev[i],next[i]-prev[i]).length()*.5f;assert(a>1e-9f&&b>1e-9f);minArea=std::min(minArea,std::min(a,b));shellTris+=2;}
   prev=next;
  }
  for(auto&c:bs)if(c.active&&c.depth>0&&c.depth<=2&&c.radius_um0>25000){
   auto it=std::find_if(bs.begin(),bs.end(),[&](auto const&b){return b.id==c.parent_id;});assert(it!=bs.end());auto& par=*it;
   V center=vu(C::point_um(par,c.attach_q16)),child=vu(c.start_um);attach=max(attach,(child-center).length());joins++;
   // Conservative ring containment bound using parent's smallest sampled radius and actual child start ring.
   float pm=1e9f,cm=0;for(unsigned j=0;j<32;j++){pm=min(pm,(vu(C::surface_um(par,c.attach_q16,j))-center).length());auto a=r.ring(c,t,anchor,0,j,32,0);cm=max(cm,(a-anchor-child).length());}
   minParent=min(minParent,pm);maxChild=max(maxChild,cm);maxRatio=max(maxRatio,cm/pm);contained+=cm<=pm+.001f;
   for(unsigned j=0;j<32;j++){auto q=r.ring(c,t,anchor,32768,j,32,0)-(anchor+vu(C::surface_um(c,32768,j)));maxTransition=max(maxTransition,q.length());}
  }
 }
 assert(r.miss==0&&groundGap<.0001f&&checks>5000&&attach<.0001f&&joins>0&&contained==joins);
 std::cout<<"root_geometry checked_vertices="<<checks<<" base_ring_vertices="<<baseVerts<<" shell_triangles="<<shellTris<<" min_triangle_area_m2="<<minArea<<" ground_contact_error_m="<<groundGap<<" ground_miss="<<r.miss<<" max_radial_gain="<<r.maxRadiusRatio<<" joins="<<joins<<" exact_center_attachment_m="<<attach<<" conservative_start_ring_contained="<<contained<<" worst_child_parent_radius_ratio="<<maxRatio<<" half_child_unchanged_m="<<maxTransition<<"\n";
}
