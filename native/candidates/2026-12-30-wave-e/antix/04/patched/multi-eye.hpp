// Included inside teef_human. Source eye material faces determine exclusive vertices.
struct MultiEyes {
 bool valid=false;V centre[2]{};std::vector<uint8_t> tags;
};
inline const MultiEyes&multiEyes(unsigned who,int lod){
 static std::array<std::array<MultiEyes,3>,10> cache=[](){
  std::array<std::array<MultiEyes,3>,10> result;
  for(unsigned i=0;i<10;i++){
   const auto&p=population[i];int eye=-1;for(unsigned m=0;m<p.mats.size();m++)if(p.mats[m].name.size()>=5&&p.mats[m].name.substr(p.mats[m].name.size()-5)==".eyes")eye=int(m);
   if(eye<0)continue;
   for(int l=0;l<3;l++){
    auto&c=result[i][l];auto&m=p.lod[l];c.tags.assign(m.v.size(),0);std::vector<uint8_t> other(m.v.size());
    for(auto&f:m.f)for(unsigned ix:f.i){if(f.mat==eye)c.tags[ix]=m.v[ix].p.x<0?1:2;else other[ix]=1;}
    V lo[2]{{1e6f,1e6f,1e6f},{1e6f,1e6f,1e6f}},hi[2]{{-1e6f,-1e6f,-1e6f},{-1e6f,-1e6f,-1e6f}};int n[2]{};bool ok=true;
    for(unsigned v=0;v<m.v.size();v++)if(c.tags[v]){
     auto&a=m.v[v];auto k=c.tags[v]-1;ok&=!other[v]&&a.weight[0]==255&&a.joint[0]==0;n[k]++;
     lo[k]={std::min(lo[k].x,a.p.x),std::min(lo[k].y,a.p.y),std::min(lo[k].z,a.p.z)};hi[k]={std::max(hi[k].x,a.p.x),std::max(hi[k].y,a.p.y),std::max(hi[k].z,a.p.z)};
    }
    for(int k=0;k<2;k++){auto d=hi[k]-lo[k];ok&=n[k]>=8&&d.x>.01f&&d.x<.06f&&d.y>.01f&&d.y<.06f&&d.z>.008f&&d.z<.06f;c.centre[k]=l?result[i][0].centre[k]:(hi[k]+lo[k])*.5f;}
    c.valid=ok&&(!l||result[i][0].valid);
   }
  }return result;
 }();
 return cache.at(who).at(lod);
}
