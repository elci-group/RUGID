#pragma once
// Render only the same fictional fixture state using original E20 native Frame.
// No geographical meshes are loaded, and no real structure is modelled.
namespace teef_structure_test {
inline void sphere(Frame&f,V p,float r,V tint){
 constexpr int rings=12,sides=24;
 auto P=[&](int j,int i){float a=pi*float(j)/rings,b=2*pi*float(i)/sides;return V{sinf(a)*cosf(b),cosf(a),sinf(a)*sinf(b)};};
 auto T=[&](V a,V b,V c){auto q=[&](V n){float k=.45f+.55f*clamp(n.dot(V{.38f,.84f,.38f}.normal()));return Point{f.camera(p+n*r),0,0,tint*k};};f.tri(q(a),q(b),q(c),Frame::SOLID);};
 for(int j=0;j<rings;j++)for(int i=0;i<sides;i++){V a=P(j,i),b=P(j,i+1),c=P(j+1,i+1),d=P(j+1,i);if(j)T(a,b,c);if(j+1<rings)T(a,c,d);}
}
inline int gallery(){
 try{
 auto park=std::make_unique<Park>();auto f=std::make_unique<Frame>(*park,false);f->resolution(0);
 f->eye={4.8f,3.1f,5.2f};V target={0,1.05f,0};f->forward=(target-f->eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();f->focus=f->width*.88f;f->t=0;f->wet=0;f->haze={20,28,40};f->useLuminar=false;
 World w(fixture());Stats st;std::vector<float> loads(4);
 auto render=[&](int index){
   std::fill(f->image.begin(),f->image.end(),pack(V{31,39,52}));std::fill(f->depth.begin(),f->depth.end(),0.f);f->tris.clear();for(auto &b:f->bins)b.clear();
   // Static floor visual follows the exact two triangle fixture region around
   // the visible area; grid lines are purely diagnostic to judge translation.
   f->face({-5,0,-5},{5,0,-5},{5,0,5},{-5,0,5},{62,74,86});
   for(int i=-4;i<=4;i++){f->pole({float(i),.001f,-4},{float(i),.001f,4},.005f,{104,115,123});f->pole({-4,.001f,float(i)},{4,.001f,float(i)},.005f,{104,115,123});}
   const auto& D=w.definition();for(unsigned j=0;j<D.bonds.size();j++){
     if(w.state().damage[j]>=1)continue;auto b=D.bonds[j];f->pole(w.position(b.child),w.position(b.parent),.023f,{112,198,202});
   }
   for(auto n:D.nodes)sphere(*f,w.position(n.id),n.radius,role(n.role)->debugTint);
   f->raster();std::string path="fixture-native-"+std::to_string(index)+".jpg";std::string cmd="convert -size "+std::to_string(f->width)+"x"+std::to_string(f->height)+" -depth 8 RGB:- -sampling-factor 4:4:4 -quality 91 "+path;
   FILE*out=popen(cmd.c_str(),"w");req(out!=nullptr,"visual pipe");for(auto pixel:f->image){unsigned char c[3]={(unsigned char)pixel,(unsigned char)(pixel>>8),(unsigned char)(pixel>>16)};req(fwrite(c,1,3,out)==3,"visual output");}req(pclose(out)==0,"image write");
   std::cout<<"frame="<<index<<" tick="<<w.state().tick<<" rooted="<<st.rooted<<" detached="<<st.detached<<" broken="<<st.broken<<" native_submitted="<<f->tris.size()<<"\n";
 };
 for(int i=0;i<120;i++)req(w.tick(loads,st),"gallery initial");
 render(0);loads[3]=3;for(int i=0;i<120;i++)req(w.tick(loads,st),"gallery alternate");render(1);
 loads[3]=9;while(w.state().islands.empty())req(w.tick(loads,st),"gallery release");for(int i=0;i<24;i++)req(w.tick(loads,st),"gallery descent");render(2);
 for(int i=0;i<480;i++)req(w.tick(loads,st),"gallery settle");render(3);return 0;
 }catch(const std::exception&e){fprintf(stderr,"STRUCTURE VISUAL HOLD: %s\n",e.what());return 92;}
}
}
