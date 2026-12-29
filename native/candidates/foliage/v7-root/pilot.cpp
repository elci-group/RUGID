#include "render-leaf.hpp"
#include "canonical-build.hpp"
#include "leaf-shapes.hpp"
#include "compound.hpp"
#include "build-site.hpp"
#include <sys/resource.h>
#include <memory>
#include <set>
#include <iomanip>
#include <numeric>
#include <chrono>
#include <cassert>
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
#ifndef NATIVE_BATCH_LIMIT
#define NATIVE_BATCH_LIMIT 8192
#endif
constexpr size_t LIMIT_BATCH=NATIVE_BATCH_LIMIT;
static V vv(leaves::Vec p){return{p.x,p.y,p.z};}
static V vu(T::Vec3 p){return{p.x*1e-6f,p.y*1e-6f,p.z*1e-6f};}
#include "root-support.hpp"
struct Stat{uint64_t compoundLeaves=0,compoundLeaflets=0,compoundLamina=0,compoundStem=0;float compoundAttach=0;uint64_t resident=0,active=0,inside=0,culled=0,low=0,mid=0,high=0,pointWrites=0,leafTri=0,woodTri=0,submitted=0,flushes=0,woodyPaths=0,woodCull=0,woodRibbon=0,pixels=0,tex=0,leafColour=0,leafTransmission=0;size_t scratch=0;};
struct Stream{
 struct Stem{C::CubicBranch b;uint16_t ti,ordinal;float arc;};std::vector<Stem> stemCache;
 Frame &f;Stat k;RootSupport root;bool improved=false;std::vector<float> substrateDepth;const V sun={250,1250,-190};uint32_t tick=0;
 Stream(Frame&f):f(f){f.tris.reserve(LIMIT_BATCH+32);}
 void flush(){if(f.tris.empty())return;size_t s=f.tris.capacity()*sizeof(Tri);for(auto& b:f.bins)s+=b.capacity()*sizeof(int);k.scratch=std::max(k.scratch,s);k.submitted+=f.tris.size();k.flushes++;f.raster();f.tris.clear();for(auto&b:f.bins)b.clear();}
 void bounded(){if(f.tris.size()>=LIMIT_BATCH)flush();}
 void tri(V a,V b,V c,float ua,float va,float ub,float vb,float uc,float vc,V tint,int tex,bool leaf){if(cross(b-a,c-a).length()<1e-10f)return;
  auto p=[&](V v,float x,float y){return Point{f.camera(v),x,y,tint};};
  f.tri(p(a,ua,va),p(b,ub,vb),p(c,uc,vc),tex,.03f);if(leaf)k.leafTri++;else k.woodTri++;bounded();}
 void reset(V eye,V look,float focal,uint32_t t,bool on){f.eye=eye;f.forward=(look-eye).normal();f.right=f.forward.side().normal();f.up=cross(f.right,f.forward).normal();f.focus=f.width*focal;tick=t;f.t=12;f.wet=0;f.fogRamp=0;f.useLuminar=on;f.regionalLights.clear();f.regionalLights.push_back({sun,110.f});f.tris.clear();for(auto&b:f.bins)b.clear();f.texmatShaded.fill(0);f.shadowSamples.fill(0);f.leafColourSamples.fill(0);f.leafTransmissionSamples.fill(0);for(auto&w:f.wheelSamples)w.fill(0);f.image.assign(f.width*f.height,pack(V{157,186,211}));f.depth.assign(f.image.size(),0.f);k={};
    // Integration probe uses exact original scene triangles, supplied separately; no synthetic inspection floor.
    substrateDepth=f.depth;
 }
 static V sway(V p,uint32_t tick){return vv(leaves::Renderer::sway({p.x,p.y,p.z},tick));}
 void wood(const C::CubicBranch&b,const T::State&t,V anchor,unsigned ordinal,float baseArc){
   k.woodyPaths++;V a=vu(b.start_um)+anchor,z=vu(b.end_um)+anchor,cp=f.camera((a+z)*.5f);float chord=(z-a).length(),rad=b.radius_um0*1e-6f;
   if(!f.visible((a+z)*.5f,chord*.7f+rad,500)){k.woodCull++;return;}
   float d=max(.15f,cp.z),wp=f.focus*rad/d,lp=f.focus*chord/d;
   if(wp<.14f&&lp<.7f){k.woodCull++;return;}
   if(wp<.40f&&b.depth>=3){
     k.woodRibbon++;unsigned segments=std::clamp(unsigned(lp/4)+1u,1u,6u);
     V a0=sway(anchor+vu(b.start_um),tick);float axial=baseArc;
     for(unsigned j=1;j<=segments;j++){
       V a1=sway(anchor+vu(C::point_um(b,j*65535/segments)),tick);V axis=(a1-a0).normal(),side=cross(axis,(f.eye-(a0+a1)*.5f).normal()).normal();float radius0=C::radius_um(b,(j-1)*65535/segments)*1e-6f,radius1=C::radius_um(b,j*65535/segments)*1e-6f;
       // Actual projected area, no forced one-pixel width; two-sided ribbon is far LOD only.
       float h=axial+(a1-a0).length(),v0=axial/.32f,v1=h/.32f;V tint=V{225,225,225}*(.70f+.30f*std::abs(cross(side,axis).dot((sun-a0).normal())));
       int tex=Frame::DIESEL_FIRST+2*unsigned(t.species);
       tri(a0-side*radius0,a0+side*radius0,a1+side*radius1,0,v0,1,v0,1,v1,tint,tex,false);
       tri(a0-side*radius0,a1+side*radius1,a1-side*radius1,0,v0,1,v1,0,v1,tint,tex,false);axial=h;a0=a1;
     }return;
   }
   unsigned R=wp>8?16:wp>2?8:4,N=std::clamp(unsigned(lp/18)+1u,2u,20u);
   if(b.depth==0){R=improved?128:(wp>16?32:16);N=std::max(8u,N);}
   if(ordinal){R=4;N=std::min(N,4u);}
   unsigned mat=66+2*unsigned(t.species)+(b.depth<=1&&b.radius_um0>80000);float repeat=(b.depth<=1&&b.radius_um0>80000)?.43f:.32f;
   uint64_t r=T::mix(t.seed^b.id^uint64_t(ordinal)*0xa24baed4963ee407ull);float u0=(r&65535)/65536.f,v0=float(T::mix(t.seed)&65535)/65536.f;
   unsigned wraps=std::max(1u,unsigned(std::lround(2*pi*rad/repeat)));
   std::array<V,129> prev{},next{};std::array<float,129> prevU{},nextU{},prevV{},nextV{};std::array<float,64> axial{};axial[0]=baseArc;bool collarChart=false;
   std::vector<uint16_t> ts;for(unsigned j=0;j<=N;j++)ts.push_back(uint16_t(j*65535/N));
   if(improved&&b.depth==0){for(unsigned q:{12,30,60,100,180,300,480,750,1150,1700,2500,3600,5000,7000})ts.push_back(q);}
   if(improved&&!ordinal&&b.depth>0&&b.depth<=2&&rad>.025f){for(unsigned q:{256,512,1024,2048,4096})ts.push_back(q);}
   std::sort(ts.begin(),ts.end());ts.erase(std::unique(ts.begin(),ts.end()),ts.end());N=unsigned(ts.size()-1);
   for(unsigned j=0;j<=N;j++){
     uint16_t at=ts[j];
     if(j)axial[j]=axial[j-1]+(vu(C::point_um(b,at))-vu(C::point_um(b,ts[j-1]))).length();
     for(unsigned i=0;i<=R;i++){
      V raw=improved?root.ring(b,t,anchor,at,i,R,ordinal):anchor+vu(C::surface_um(b,at,(i%R)*32/R));
      V wind=sway(raw,tick);
      if(improved&&b.depth==0){float blend=std::clamp((raw.y-anchor.y)/.4f,0.f,1.f);wind=raw+(wind-raw)*blend;if(at==0)wind=raw;}
      next[i]=wind;
     }
     if(improved){
      nextU[0]=u0;for(unsigned i=1;i<=R;i++)nextU[i]=nextU[i-1]+(next[i]-next[i-1]).length()/repeat;
      // Chart boundary at the anatomical root collar (same exact positions, separate UV indices).
      // This avoids transporting large differential lengths of lateral roots into the upright bark.
      if(j&&b.depth==0&&!collarChart&&(vu(C::point_um(b,ts[j-1]))-vu(b.start_um)).length()>=max(.19f,rad*2.0f)){
       auto med=prevV;std::nth_element(med.begin(),med.begin()+R/2,med.begin()+R);float anchorV=med[R/2];
       for(unsigned i=0;i<=R;i++){root.chartResetM=max(root.chartResetM,std::abs(prevV[i]-anchorV)*repeat);prevV[i]=anchorV;}
       root.chartSeams++;collarChart=true;
      }
      for(unsigned i=0;i<=R;i++)nextV[i]=j?prevV[i]+(next[i]-prev[i]).length()/repeat:v0+baseArc/repeat;
     }
     if(j)for(unsigned i=0;i<R;i++){
       float u=improved?prevU[i]:u0+float(i)*wraps/R,un=improved?prevU[i+1]:u0+float(i+1)*wraps/R,
        u2=improved?nextU[i]:u,u3=improved?nextU[i+1]:un,
        va=improved?prevV[i]:v0+axial[j-1]/repeat,va2=improved?prevV[i+1]:va,
        vb=improved?nextV[i]:v0+axial[j]/repeat,vb2=improved?nextV[i+1]:vb;
       if(improved){root.uvEdgeError=max(root.uvEdgeError,fabsf((un-u)*repeat-(prev[i+1]-prev[i]).length()));root.uvEdgeError=max(root.uvEdgeError,fabsf((u3-u2)*repeat-(next[i+1]-next[i]).length()));root.uvAxisError=max(root.uvAxisError,fabsf((vb-va)*repeat-(next[i]-prev[i]).length()));root.uvAxisError=max(root.uvAxisError,fabsf((vb2-va2)*repeat-(next[i+1]-prev[i+1]).length()));root.uvEdges+=4;}

       V n=cross(prev[i+1]-prev[i],next[i+1]-prev[i]).normal(),c=(prev[i]+next[i+1])*.5f;
       V tint=V{255,255,255}*(.55f+.45f*clamp(n.dot((sun-c).normal())));
       float tt=(j-.5f)/N,aa=(i+.5f)/R,da=std::abs(aa-b.scar_azimuth/32.f);da=std::min(da,1-da);float dt=(tt-b.scar_fraction/65535.f)/.085f;float scar=std::exp(-(dt*dt+sq(da/.14f)))*b.scar_depth_permille/310.f;tint=tint*(1-.35f*scar);
       if(improved&&b.depth==0){float h=max(0.f,c.y-anchor.y),k=max(0.f,1-h/max(.22f,rad*3.4f));float a=atan2f(c.z-anchor.z,c.x-anchor.x);float phase=(T::mix(t.seed^b.id)&65535)*2*pi/65536.f;float irregular=.5f+.5f*sinf(a*4+phase+h*8);tint=mul(tint,V{1-.18f*k*irregular,1-.20f*k*irregular,1-.23f*k*irregular});}
       int route=improved&&b.depth==0&&!collarChart&&t.species==T::Species::SilverBirch?Frame::ROOT_BIRCH:Frame::DIESEL_FIRST+mat-66;
       tri(prev[i],prev[i+1],next[i+1],u,va,un,va2,u3,vb2,tint,route,false);tri(prev[i],next[i+1],next[i],u,va,u3,vb2,u2,vb,tint,route,false);
     }
     if(j==0||j==N){V cap=sway(anchor+vu(C::point_um(b,at)),tick);if(improved&&b.depth==0&&j==0){cap=anchor+vu(C::point_um(b,at));cap.y=root.ground(cap.x,cap.z,anchor.y)-.022f;}for(unsigned i=0;i<R;i++)tri(cap,next[i],next[i+1],.5f,.5f,.5f+.45f*cosf(2*pi*i/R),.5f+.45f*sinf(2*pi*i/R),.5f+.45f*cosf(2*pi*(i+1)/R),.5f+.45f*sinf(2*pi*(i+1)/R),{140,140,140},Frame::DIESEL_FIRST+mat-66,false);}
     prev=next;if(improved){prevU=nextU;prevV=nextV;}
   }
 }
 void buildWood(const Grove&g){stemCache.clear();stemCache.reserve(g.leaf.branch.size());
 for(size_t ti=0;ti<g.canonical.size();ti++){const auto&t=g.canonical[ti];auto bs=C::branches(t);std::array<float,T::MAX_BRANCH+1> arcs{};
   auto arc=[](const C::CubicBranch&b,uint16_t stop){V a=vu(b.start_um);float d=0;for(unsigned j=1;j<=12;j++){V q=vu(C::point_um(b,uint32_t(stop)*j/12));d+=(q-a).length();a=q;}return d;};
   std::array<int,T::MAX_BRANCH+1> by{};by.fill(-1);
   for(unsigned bi=0;bi<bs.size();bi++){auto& b=bs[bi];by[b.branch_index]=bi;if(!b.active)continue;if(b.parent_id){auto& par=bs.at(by.at(T::parent_index(b.branch_index)));arcs[b.branch_index]=arcs[par.branch_index]+arc(par,b.attach_q16);}
      stemCache.push_back({b,uint16_t(ti),0,arcs[b.branch_index]});
      if(b.leaf_slots)for(unsigned i=0;i<C::TWIGLETS;i++){auto w=C::twiglet(t,b,i);stemCache.push_back({w,uint16_t(ti),uint16_t(i+1),arcs[b.branch_index]+arc(b,w.attach_q16)});}
   }
 }assert(stemCache.size()==g.leaf.branch.size());}
 void buildShadow(const State&s){
   auto& sh=f.foliageShadow;V center=(vv(s.trees[0].anchor)+vv(s.trees[1].anchor))*.5f;
   sh.init(center,sun);
   for(auto&st:stemCache){
    V anchor=vv(s.trees[st.ti].anchor);auto&b=st.b;
    V a=sway(anchor+vu(b.start_um),tick);unsigned N=std::max(2u,unsigned(std::ceil((vu(b.end_um)-vu(b.start_um)).length()/.12f)));
    for(unsigned j=1;j<=N;j++){
     V c=sway(anchor+vu(C::point_um(b,j*65535/N)),tick),axis=(c-a).normal();float L=(c-a).length(),r=C::radius_um(b,(j-.5f)*65535/N)*1e-6f;
     float A=2*r*L*sqrtf(std::max(0.f,1-sq(axis.dot(sh.light))));sh.splat((a+c)*.5f,A,5.f,false);a=c;
    }
   }
   for(size_t i=0;i<s.n();i++)if(s.flags[i]&1){
    V p=sway(vv(s.pos(i)),tick);float yaw=2*pi*s.yaw[i]/65536.f,phase=2*pi*s.phase[i]/65536.f,pitch=(float(s.pitch[i])/65535.f-.5f)*pi;
    float flutter=.014f*sinf(tick*.21f+phase);p.y+=flutter;p.x+=flutter*.45f;pitch+=.14f*sinf(tick*.14f+phase);
    V a={cosf(yaw)*cosf(pitch),sinf(pitch),sinf(yaw)*cosf(pitch)},e=cross(a,Y).normal();if(e.dot(e)<.1f)e={1,0,0};V n=cross(e,a).normal();
    float sz=s.size[i]*.001f,A=sz*sz*.43f*std::abs(n.dot(sh.light));sh.splat(p,A,.83f,true);
   }sh.finish();
 }
 void woodAll(const Grove&g){assert(stemCache.size()==g.leaf.branch.size());for(auto&st:stemCache)wood(st.b,g.canonical.at(st.ti),vv(g.leaf.trees.at(st.ti).anchor),st.ordinal,st.arc);flush();}
 static std::array<float,2> outline(int j,unsigned species){auto p=leaves::Renderer::poly[j];float v=p[1],factor=1;
 switch(species){case 0:factor=1.18f+.34f*cosf(15*v);break;case 1:factor=1.12f-.25f*v;break;case 2:factor=1.02f+.29f*cosf(30*v);break;case 3:factor=.79f;break;case 4:factor=1.25f+.30f*cosf(17*v);break;case 5:factor=.72f+.2f*v;break;}p[0]*=factor;if(species==1&&j==0)p[1]=-.43f;return p;}
 void leavesAll(const State&s,int64_t filter=-1){k.resident=s.n();
 for(size_t i=0;i<s.n();i++){if(!(s.flags[i]&1)||(filter>=0&&size_t(filter)!=i))continue;k.active++;
   V original=vv(s.pos(i)),p=sway(original,tick);float yaw=2*pi*s.yaw[i]/65536.f,phase=2*pi*s.phase[i]/65536.f,pitch=(float(s.pitch[i])/65535.f-.5f)*pi;
   float flutter=.014f*sinf(tick*.21f+phase);p.y+=flutter;p.x+=flutter*.45f;pitch+=.14f*sinf(tick*.14f+phase);
   V q=f.camera(p);float sz=s.size[i]*.001f,px=q.z>.148f?f.focus*sz/q.z:0;float sx=f.cx+q.x*f.focus/max(.148f,q.z),sy=f.cy+q.y*f.focus/max(.148f,q.z);
   float margin=s.trees[s.tree[i]].species==5&&px>=5?px*1.9f:px; if(q.z<.148f||sx<-margin||sx>f.width+margin||sy<-margin||sy>f.height+margin){k.culled++;continue;}k.inside++;
   unsigned species=s.trees[s.tree[i]].species,age=1; // full summer cohort, mature; age distinction remains available.
   V axis={cosf(yaw)*cosf(pitch),sinf(pitch),sinf(yaw)*cosf(pitch)},edge=cross(axis,Y).normal();if(edge.dot(edge)<.1f)edge={1,0,0};
   V bladeN=cross(edge,axis).normal(),n=bladeN,view=(f.eye-p).normal(),light=(sun-p).normal();
   bool abaxial=n.dot(view)<0;if(abaxial)n=n*-1.f;unsigned page=78+species*4+age*2+unsigned(abaxial);float orient=.75f+.25f*leaves::un(s.id[i]+123);V tint=V{255,255,255}*(orient*(.46f+.54f*std::abs(n.dot(light))));
   if(px<1.5f){k.low++;int x=int(sx),y=int(sy);if(x<0||x>=f.width||y<0||y>=f.height)continue;size_t j=y*f.width+x;float z=1/q.z;if(z<=f.depth[j])continue;
      // Low LOD uses the same actual native TexMat/leaf optical evaluator at a mip-sized footprint, with native reciprocal depth.
      V half=(view+light).normal();TexMatTerms mat{{light.dot(edge),light.dot(axis),light.dot(n)},{half.dot(edge),half.dot(axis),half.dot(n)},min(.78f,f.regionalLights.front().incident(p))};if(f.foliageOptics&&f.useLuminar){float T=f.foliageShadow.query(p);tint=tint*(.48f+.52f*T);mat.direct*=T;f.shadowSamples[y/Frame::lines]+=(T<.98f);}auto col=f.leafSurface(tint,mat,page,.5f,.5f,64.f/max(px,.15f),y/Frame::lines,f.texmatActive());
      f.image[j]=f.scenePixel(pack(col));f.depth[j]=z;k.pointWrites++;continue;
   }
   auto point=[&](std::array<float,2> t){return p+edge*(t[0]*sz)+axis*(t[1]*sz)+bladeN*(std::abs(t[0])*.13f*sz);};
   auto uv=[](std::array<float,2> t){return std::array<float,2>{.5f+t[0],.5f+t[1]};};
   auto face=[&](std::array<float,2> a,std::array<float,2> b,std::array<float,2> c){auto u=uv(a),v=uv(b),w=uv(c);tri(point(a),point(b),point(c),clamp(u[0],.001f,.999f),clamp(u[1],.001f,.999f),clamp(v[0],.001f,.999f),clamp(v[1],.001f,.999f),clamp(w[0],.001f,.999f),clamp(w[1],.001f,.999f),tint,Frame::LEAF_FIRST+page-78,true);};
   if(px<5){k.mid++;std::array<float,2>a{0,-.49f},b{-.34f,0},c{0,.49f},d{.34f,0};face(a,b,c);face(a,c,d);}
   else{k.high++;
      if(species==5){
       uint32_t ti=s.tree[i],bi=uint16_t(s.id[i]>>16);auto br=std::lower_bound(s.branch.begin(),s.branch.end(),std::pair<uint32_t,uint32_t>{ti,bi},[](const leaves::Branch&a,auto key){return std::pair<uint32_t,uint32_t>{a.tree,a.branch}<key;});
       assert(br!=s.branch.end()&&br->tree==ti&&br->branch==bi&&br->slots);
       const auto& parent=stemCache.at(size_t(br-s.branch.begin())).b;unsigned gi=C::twig_group(parent,uint16_t(s.id[i]));auto tg=br+1+gi;assert(tg<s.branch.end()&&tg->twig==gi);
       const auto& twig=stemCache.at(size_t(tg-s.branch.begin())).b;uint16_t at=C::twig_leaf_t(parent,uint16_t(s.id[i]));V stem=sway(vv(s.trees[ti].anchor)+vu(C::point_um(twig,at)),tick);
       auto c=compound::emit(s.id[i],stem,p,axis,edge,bladeN,sz,px>=24,[&](V a,V b,V d,float ua,float va,float ub,float vb,float uc,float vc,bool lamina){tri(a,b,d,ua,va,ub,vb,uc,vc,lamina?tint:V{178,192,151},lamina?Frame::LEAF_FIRST+page-78:Frame::DIESEL_FIRST+10,lamina);});
       k.compoundLeaves++;k.compoundLeaflets+=c.leaflets;k.compoundLamina+=c.lamina;k.compoundStem+=c.stem;k.compoundAttach=std::max(k.compoundAttach,c.maxAttach);continue;
      }
      const Shape& sh=px>=24?fineShapes[species]:midShapes[species];for(unsigned j=0;j<sh.n;j++){auto& t=sh.tris[j];auto local=[&](int i){return std::array<float,2>{t.v[i][0]-.5f,t.v[i][1]-.5f};};face(local(0),local(1),local(2));}
      uint32_t ti=s.tree[i],bi=uint16_t(s.id[i]>>16);auto br=std::lower_bound(s.branch.begin(),s.branch.end(),std::pair<uint32_t,uint32_t>{ti,bi},[](const leaves::Branch&a,auto key){return std::pair<uint32_t,uint32_t>{a.tree,a.branch}<key;});
      if(br!=s.branch.end()&&br->tree==ti&&br->branch==bi){if(br->slots){unsigned gi=(uint16_t(s.id[i])-1u)*C::TWIGLETS/br->slots;auto tg=br+1+gi;assert(tg<s.branch.end()&&tg->twig==gi&&tg->tree==ti&&tg->branch==bi);br=tg;}
        V stem=sway(vv(leaves::branchclosest(*br,{original.x,original.y,original.z})),tick);static constexpr float petioleV[6]={-0.445f,-0.385f,-0.46f,-0.46f,-0.433f,-0.46f};V tip=p+axis*(petioleV[species]*sz),side=cross(tip-stem,f.eye-stem).normal()*max(.0006f,sz*.009f);
        int tex=Frame::DIESEL_FIRST+species*2;tri(stem-side,stem+side,tip+side,0,0,1,0,1,1,{190,188,165},tex,false);tri(stem-side,tip+side,tip-side,0,0,1,1,0,1,{190,188,165},tex,false);}
   }
 }flush();k.tex=f.texmatPixels();k.leafColour=f.leafColourPixels();k.leafTransmission=f.leafTransmissionPixels();k.pixels=0;for(size_t j=0;j<f.depth.size();j++)k.pixels+=f.depth[j]>substrateDepth[j]+1e-8f;assert(k.active==k.inside+k.culled&&k.inside==k.low+k.mid+k.high);
 }
 uint64_t hash()const{uint64_t h=1469598103934665603ull;for(auto p:f.image)h=leaves::F(h,p);return h;}
 void save(const std::string&name){std::ofstream o(name,std::ios::binary);o<<"P6\n"<<f.width<<" "<<f.height<<"\n255\n";for(auto q:f.image){char c[]={char(q),char(q>>8),char(q>>16)};o.write(c,3);}}
 void report(const char* view,bool on,double ms){std::cout<<view<<" luminar="<<on<<" resident="<<k.resident<<" active="<<k.active<<" inside="<<k.inside<<" culled="<<k.culled<<" low="<<k.low<<" mid="<<k.mid<<" high="<<k.high<<" lowDepthWrites="<<k.pointWrites<<" woodPaths="<<k.woodyPaths<<" woodCulled="<<k.woodCull<<" woodRibbon="<<k.woodRibbon<<" woodTri="<<k.woodTri<<" leafTri="<<k.leafTri<<" compoundLeaves="<<k.compoundLeaves<<" compoundLeaflets="<<k.compoundLeaflets<<" compoundLamina="<<k.compoundLamina<<" compoundStem="<<k.compoundStem<<" compoundAttachM="<<k.compoundAttach<<" nativeSubmitted="<<k.submitted<<" batches="<<k.flushes<<" peakScratch="<<k.scratch<<" depthPixels="<<k.pixels<<" texmatSamples="<<k.tex<<" leafColourSamples="<<k.leafColour<<" transmittedSamples="<<k.leafTransmission<<" frameHash="<<hash()<<" shadowSamples="<<std::accumulate(f.shadowSamples.begin(),f.shadowSamples.end(),uint64_t(0))<<" shadowBytes="<<f.foliageShadow.bytes()<<" shadowLeaves="<<f.foliageShadow.nLeaf<<" shadowWood="<<f.foliageShadow.nWood<<" shadowOverflow="<<f.foliageShadow.overflow<<" leafOverflow="<<f.foliageShadow.leafOverflow<<" woodOverflow="<<f.foliageShadow.woodOverflow<<" rootGroundSamples="<<root.groundSamples<<" rootMiss="<<root.miss<<" rootContactM="<<root.maxContactError<<" uvEdges="<<root.uvEdges<<" uvCircumferentialErrorM="<<root.uvEdgeError<<" uvAxialErrorM="<<root.uvAxisError<<" chartSeams="<<root.chartSeams<<" chartResetM="<<root.chartResetM<<" rootRadiusRatio="<<root.maxRadiusRatio<<" collarRatio="<<root.maxCollarRatio<<" collarVertices="<<root.collarRings<<" ms="<<ms<<std::endl;}
};
struct Vertex{float x,y,z,u,v;};struct Triangle{unsigned char role,r,g,b;Vertex pts[3];};static_assert(sizeof(Triangle)==64);
static bool removed(unsigned i){for(auto r:removeRanges)if(i>=r.first&&i<r.second)return true;return false;}
static void drawStatic(Stream& z,const char*path,bool replacement){
 auto&f=z.f;std::ifstream in(path,std::ios::binary);char magic[8];uint32_t n;in.read(magic,8);in.read((char*)&n,4);assert(!memcmp(magic,"WLTRI01\0",8)&&n==106566);
 unsigned records=0,skipped=0;Triangle x{};
 for(unsigned idx=0;idx<n;idx++){in.read((char*)&x,sizeof x);assert(in);if(replacement&&removed(idx)){skipped++;continue;}records++;assert(x.role>=66&&x.role<=83);
  auto v=[&](int i){return V{x.pts[i].x,x.pts[i].y,x.pts[i].z};};V a=v(0),b=v(1),c=v(2);V normal=cross(b-a,c-a).normal();V tint=V{float(x.r),float(x.g),float(x.b)}*(.55f+.45f*clamp(normal.dot((z.sun-(a+b+c)*(1.f/3)).normal())));
  auto q=[&](int i){return Point{f.camera(v(i)),x.pts[i].u,x.pts[i].v,tint};};
  f.tri(q(0),q(1),q(2),Frame::DCE_FIRST+x.role-66,.03f);z.bounded();
 }
 z.flush();assert(in.peek()==EOF&&records==(replacement?101678u:106566u)&&skipped==(replacement?4888u:0u));
 z.substrateDepth=f.depth;std::cout<<"static_records "<<records<<" skipped "<<skipped<<" static_nativeSubmitted "<<z.k.submitted<<" static_tex "<<f.texmatPixels()<<std::endl;
}
int main(int argc,char**argv){
 assert(argc==6);auto g=buildSite();auto&s=g.leaf;auto cs=s.checksum(),ts=canonical_checksum(g);uint64_t meta=1469598103934665603ull;
 for(size_t i=0;i<s.n();i++){meta=leaves::F(meta,s.id[i]);meta=leaves::F(meta,s.phase[i]);meta=leaves::F(meta,s.flags[i]);meta=leaves::F(meta,s.yaw[i]);meta=leaves::F(meta,s.pitch[i]);meta=leaves::F(meta,s.season[i]);meta=leaves::F(meta,s.size[i]);}
 assert(ts==10165848453775589493ull&&s.n()==61439);std::cout<<"metadata_hash "<<meta<<std::endl;
 auto p=std::make_unique<Park>();auto f=std::make_unique<Frame>(*p,Frame::DistrictProbeTag{});f->resolution(1);f->barkCouponMode=true;f->loadBarkAlbedo(argv[2]);assert(f->loadLeafAtlas(argv[3]));f->useLuminar=true;assert(f->texmatActive());for(unsigned i=66;i<121;i++)for(unsigned mip=0;mip<7;mip++)assert(f->texmatBank.tile(i,mip));f->useCharacterShadows=false;f->tris.clear();f->tris.shrink_to_fit();Stream z(*f);z.improved=atoi(argv[5])!=0;f->foliageOptics=z.improved;f->rootAnchors={vv(s.trees[0].anchor),vv(s.trees[1].anchor)};f->loadBasal(std::getenv("ROOT_BARK_RGB"));z.buildWood(g);if(z.improved)z.root.load(argv[1]);
 int view=atoi(argv[4]);V eye=view?V{-3.f,19.f,8.f}:V{-13.f,5.4f,14.f},look=view?V{-27.f,3.f,25.f}:V{-25.f,4.3f,24.f};float focal=view?.84f:.78f;
 if(view==2){eye={-28.15f,1.65f,23.45f};look={-26.5f,.98f,25.5f};focal=1.1f;}
 if(view==3){eye={-29.f,4.3f,23.2f};look={-26.5f,3.8f,25.5f};focal=.92f;}
 std::cout<<"resident "<<s.n()<<" packed_bytes "<<s.capacity_bytes()<<" leaf_atlas_bytes "<<f->leafAtlasBytes()<<" bank_bytes "<<f->texmatBank.byteSize()<<" stable_leaf_hash "<<cs<<" stable_tree_hash "<<ts<<std::endl;
 for(int replacement=1;replacement<=1;replacement++)for(int on=0;on<=1;on++){
  auto begin=std::chrono::steady_clock::now();z.reset(eye,look,focal,0,on);if(z.improved&&on){auto start=std::chrono::steady_clock::now();z.buildShadow(s);std::cout<<"shadowBuild_ms "<<std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()<<" area "<<f->foliageShadow.area<<" projected "<<f->foliageShadow.projected<<std::endl;}drawStatic(z,argv[1],replacement);
  if(replacement){z.woodAll(g);z.leavesAll(s);}
  else{z.k.pixels=0;for(auto d:f->depth)z.k.pixels+=d>0;z.k.tex=f->texmatPixels();}
  std::string label=z.improved?"v7-root-optics":"v7-base";auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();z.report(label.c_str(),on,ms);z.save(label+(on?"-on.ppm":"-off.ppm"));
  assert(s.checksum()==cs&&canonical_checksum(g)==ts);
 }
 if(z.improved)assert(z.root.miss==0&&z.root.maxContactError<.0001f&&f->foliageShadow.overflow==0);return 0;
}
