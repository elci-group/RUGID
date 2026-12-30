// OBB-local triangle test using the three box axes, triangle normal and
// nine edge-cross-axis candidates. Touching a geometric face is permitted;
// explicitly shrink by the reporting clearance before invoking.
inline bool taskTriBox(V a,V b,V c,V e){
 auto separates=[&](V axis){float v=axis.dot(a),w=axis.dot(b),u=axis.dot(c),r=fabsf(axis.x)*e.x+fabsf(axis.y)*e.y+fabsf(axis.z)*e.z;return std::min({v,w,u})>r||std::max({v,w,u})<-r;};
 for(V ax:{V{1,0,0},V{0,1,0},V{0,0,1}})if(separates(ax))return false;
 V ab=b-a,bc=c-b,ca=a-c;if(separates(cross(ab,bc)))return false;
 for(V edge:{ab,bc,ca})for(V ax:{V{1,0,0},V{0,1,0},V{0,0,1}})if(separates(cross(edge,ax)))return false;
 return true;
}
struct TaskBoxScan{
 uint64_t total=0,narrow=0,hit=0;unsigned worstFace=0;float worstDepth=0;float margin=.00002f;
 std::vector<V> q;std::vector<unsigned char> flags;
 void test(const std::vector<V>&world,const teef_human::Lod&mesh,V centre,V r,V f,V dim){
  auto e=dim-V{margin,margin,margin};q.resize(world.size());flags.resize(world.size());
  for(size_t i=0;i<world.size();i++){V d=world[i]-centre,p{d.dot(r),d.y,d.dot(f)};q[i]=p;flags[i]=(p.x<-e.x)|((p.x>e.x)<<1)|((p.y<-e.y)<<2)|((p.y>e.y)<<3)|((p.z<-e.z)<<4)|((p.z>e.z)<<5);}
  total+=mesh.f.size();for(auto&t:mesh.f){unsigned a=t.i[0],b=t.i[1],c=t.i[2];if(flags[a]&flags[b]&flags[c])continue;narrow++;if(taskTriBox(q[a],q[b],q[c],e)){hit++;float lo=margin,hi=std::min({dim.x,dim.y,dim.z});for(int i=0;i<16;i++){float mid=(lo+hi)*.5f;V h=dim-V{mid,mid,mid};if(taskTriBox(q[a],q[b],q[c],h))lo=mid;else hi=mid;}if(lo>worstDepth){worstDepth=lo;worstFace=unsigned(&t-mesh.f.data());}}}
 }
};
