from pathlib import Path
base=Path("/tmp/sol-merge-1515")
dst=Path("/tmp/sol-wall24/src")
def replace(x,a,b):
 assert x.count(a)==1,(a,x.count(a))
 return x.replace(a,b)
s=(base/"merged/render.hpp").read_text()
s=replace(s,' bool wallTexmatEnabled=false;', ''' bool wallTexmatEnabled=false;
 bool eastBrickEnabled=false;
 bool eastBrickActive()const{return eastBrickEnabled&&useLuminar&&texmatActive()&&texmatBank.tile(3);}''')
s=replace(s,'    wallTexmatEnabled=wallFlag&&std::strcmp(wallFlag,"1")==0;', '''    wallTexmatEnabled=wallFlag&&std::strcmp(wallFlag,"1")==0;
    const char* brickFlag=std::getenv("TEEF_EAST_BRICK_TEXMAT");
    eastBrickEnabled=brickFlag&&std::strcmp(brickFlag,"1")==0;''')
s=replace(s,'   if(wallMaterial!=tex||!wallTexmatEligible(wallMaterial))wallMaterial=-1;', '''   const bool eastBrick=tex==SOLID&&wallMaterial==3&&eastBrickActive();
   if(!eastBrick&&(wallMaterial!=tex||!wallTexmatEligible(wallMaterial)))wallMaterial=-1;''')
s=replace(s,'?texmatTerms(a,b,c,tex):TexMatTerms{});','?texmatTerms(a,b,c,eastBrick?3:tex):TexMatTerms{});')
s=replace(s,' void box(V p,V x,V y,V z,V col,int tex=SOLID){',''' void eastBrickFace(V a,V b,V c,V d,V col){
   if(!eastBrickActive()){face(a,b,c,d,col);return;}
   const float u=(b-a).span()*.5f,v=((c.y-b.y)+(d.y-a.y))*.25f;
   Point l={camera(a),0,0,col},r={camera(b),u,0,col},p={camera(c),u,v,col},q={camera(d),0,v,col};
   tri(l,r,p,SOLID,.2f,3);tri(l,p,q,SOLID,.2f,3);
 }
 void box(V p,V x,V y,V z,V col,int tex=SOLID){''')
s=replace(s,'       if(useFurnitureTexmat&&texmatActive()&&t.legacyFurniture!=teef_furniture::Role::None){','''       if(t.tex==SOLID&&t.wallMaterial==3&&eastBrickActive()){
         const float u=(l.u+du*f)*depthM,v=(l.v+dv*f)*depthM;
         float footprint=t.lod*depthM*(1280.f/width);unsigned bits;memcpy(&bits,&footprint,4);
         int lod=min(6,max(0,int(bits>>23)-127));
         rgb0=finishTexmat(rgb0,t.material,3,u,v,lod,lo/lines);++wallTexmatShaded[lo/lines];
#ifdef SOL_WALL_PROBE
         wallProbeMask[i]=1;
#endif
       }
       if(useFurnitureTexmat&&texmatActive()&&t.legacyFurniture!=teef_furniture::Role::None){''')
(dst/'render.hpp').write_text(s)
s=(base/'base/east_structures.hpp').read_text()
s=replace(s,'V p{};float ht=0,radius=0;uint32_t id=0;','V p{};float ht=0,radius=0;uint32_t id=0;bool brickSouthEvidence=false;')
s=replace(s,'      if(off+4>v.size())return false;','      const size_t recordStart=off;\n      if(off+4>v.size())return false;')
s=replace(s,'      b.p=b.p/float(vertices);','      static constexpr unsigned char expected[]="\\xba\\x00\\x10\\x00\\xa8\\xe8\\xff\\xff\\xb5\\x0e\\x00\\x00\\xc6\\xe8\\xff\\xff\\xc8\\x0e\\x00\\x00\\xe4\\xe8\\xff\\xff\\x17\\x0f\\x00\\x00\\xcb\\xe8\\xff\\xff\\x21\\x0f\\x00\\x00\\xdc\\xe8\\xff\\xff\\x4e\\x0f\\x00\\x00\\x85\\xe8\\xff\\xff\\x6d\\x0f\\x00\\x00\\x7b\\xe8\\xff\\xff\\x62\\x0f\\x00\\x00\\x84\\xe8\\xff\\xff\\x55\\x0f\\x00\\x00\\x7c\\xe8\\xff\\xff\\x3e\\x0f\\x00\\x00\\x6e\\xe8\\xff\\xff\\x43\\x0f\\x00\\x00\\x3e\\xe8\\xff\\xff\\xc3\\x0e\\x00\\x00\\x63\\xe8\\xff\\xff\\xb5\\x0e\\x00\\x00\\x63\\xe8\\xff\\xff\\xa4\\x0e\\x00\\x00\\x6f\\xe8\\xff\\xff\\x9a\\x0e\\x00\\x00\\x76\\xe8\\xff\\xff\\xae\\x0e\\x00\\x00\\xa0\\xe8\\xff\\xff\\x9e\\x0e\\x00\\x00"; b.brickSouthEvidence=(b.id==0x800003c4u&&vertices==16&&height==186&&off-recordStart==sizeof(expected)-1&&memcmp(v.data()+recordStart,expected,sizeof(expected)-1)==0);\n      b.p=b.p/float(vertices);')
s=replace(s,'       f.face(ground[i],ground[j],roof[j],roof[i],tone*light);','       if(b.brickSouthEvidence&&i==4)f.eastBrickFace(ground[i],ground[j],roof[j],roof[i],tone*light);\n       else f.face(ground[i],ground[j],roof[j],roof[i],tone*light);')
(dst/'east_structures.hpp').write_text(s)
