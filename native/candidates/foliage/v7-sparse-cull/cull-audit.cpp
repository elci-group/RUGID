#define main native_proof_entry
#include "native-grove.cpp"
#undef main
int main(){
 auto g=build(500000,20);auto&s=g.leaf;auto p=std::make_unique<Park>();auto f=std::make_unique<Frame>(*p,Frame::DistrictProbeTag{});f->resolution(1);Stream z(*f);z.buildGroups(s);
 uint64_t rejects=0,checks=0,miss=0,maxskip=0,minskip=UINT64_MAX;
 for(unsigned c=0;c<32;c++){
  float phi=c*2*pi/32,rad=c%4==0?180.f:c%4==1?32.f:c%4==2?8.f:1.5f;V target=vv(s.trees[c%s.trees.size()].anchor)+V{0,5.f+(c%4)*2.f,0};
  f->eye=target+V{rad*cosf(phi),rad*.25f,rad*sinf(phi)};f->forward=(target-f->eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();f->focus=f->width*(.4f+.03f*(c%13));uint64_t skip=0;uint32_t tick=c*23;
  for(auto& q:z.groups)if(z.groupOutside(q)){rejects++;for(size_t i=q.begin;i<q.end;i++)if(s.flags[i]&1){checks++;skip++;V pos=vv(s.pos(i));float phase=2*pi*s.phase[i]/65536.f;
    // Independently expand exact world sway and original fine-frustum equation.
    float w=std::sin(tick*.055f+pos.x*.08f+pos.z*.11f)*(.002f*pos.y+.0005f*pos.y*pos.y),flutter=.014f*sinf(tick*.21f+phase);
    V v=pos+V{w+.45f*flutter,flutter,.45f*w}-f->eye;float a=v.dot(f->right),b=-v.dot(f->up),depth=v.dot(f->forward);
    float size=s.size[i]*.001f,px=depth>.148f?f->focus*size/depth:0,screenX=f->cx+a*f->focus/max(.148f,depth),screenY=f->cy+b*f->focus/max(.148f,depth);float margin=s.trees[s.tree[i]].species==5&&px>=5?px*1.9f:px;
    bool outside=depth<.148f||screenX<-margin||screenX>f->width+margin||screenY<-margin||screenY>f->height+margin;miss+=!outside;
  }}maxskip=std::max(maxskip,skip);minskip=std::min(minskip,skip);
 }
 std::cout<<"random_camera_cases=32 rejected_groups="<<rejects<<" independently_checked_skipped_active_leaves="<<checks<<" false_culls="<<miss<<" min_skip="<<minskip<<" max_skip="<<maxskip<<" exact_carrier_hash="<<s.checksum()<<" group_cache_bytes="<<z.groups.capacity()*sizeof(Stream::Group)<<"\n";assert(miss==0&&checks>1000000);
}
