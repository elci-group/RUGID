from pathlib import Path
P=Path('.')
s=Path('/tmp/rugid-dlt-sided-0645/luminar-unified.hpp').read_text()
s=s.replace('bool sidedIncident=false;};','bool sidedIncident=false;bool sparseIncident=false;};')
s=s.replace('struct Response{Coefficients coefficients;', '''// Exact rank-coded active incident records. A key is (node, side, branch).
// The layout is determined by source coefficient support, NOT current source flux.
// A zero cue can therefore turn on without allocation or visibility retrace.
inline unsigned pop16(uint32_t x){x=x-((x>>1)&0x5555u);x=(x&0x3333u)+((x>>2)&0x3333u);x=(x+(x>>4))&0x0f0fu;x+=x>>8;return x&31u;}
struct IncidentGrid{
 std::vector<uint16_t> mask;
 std::vector<uint32_t> base;
 std::vector<RGB> values;
 bool active()const{return !mask.empty();}
 size_t bytes()const{return mask.capacity()*sizeof(uint16_t)+base.capacity()*sizeof(uint32_t)+values.capacity()*sizeof(RGB);}
 void clear(){std::vector<uint16_t>().swap(mask);std::vector<uint32_t>().swap(base);std::vector<RGB>().swap(values);}
 uint32_t index(uint32_t k,unsigned stride)const{
  auto m=mask[k/stride];unsigned bit=1u<<(k%stride);
  if(!(m&bit))return UINT32_MAX;
  return base[k/stride]+pop16(m&(bit-1));
 }
 RGB get(uint32_t k,unsigned stride)const{auto i=index(k,stride);return i==UINT32_MAX?RGB{}:values[i];}
};
struct Response{Coefficients coefficients;''')
s=s.replace('std::vector<Response> cache;std::vector<RGB> out;bool ready','std::vector<Response> cache;std::vector<RGB> out;IncidentGrid sparse;mutable std::vector<RGB> exportDense;bool ready')
old=''' void aggregate(){size_t count=0;for(auto& c:cache){count+=c.coefficients.size();if(count>cfg.maxRecords)throw std::runtime_error("total record budget");}out.assign(size_t(offsets.back())*stride(),{});for(unsigned i=0;i<src.size();i++)for(size_t j=0;j<cache[i].coefficients.size();j++){auto& c=cache[i].coefficients;auto k=c.keys[j];out[k]=out[k]+c.value(j).mul(src[i].flux);}}'''
new=''' RGB valueAt(uint32_t k)const{return sparse.active()?sparse.get(k,stride()):out[k];}
 void addAt(uint32_t k,RGB delta){
  if(sparse.active()){auto i=sparse.index(k,stride());if(i==UINT32_MAX)throw std::logic_error("sparse support");
   sparse.values[i]=sparse.values[i]+delta;if(!exportDense.empty())exportDense[k]=sparse.values[i];}
  else out[k]=out[k]+delta;
 }
 void aggregate(){
  size_t count=0;for(auto& c:cache){count+=c.coefficients.size();if(count>cfg.maxRecords)throw std::runtime_error("total record budget");}
  const size_t nodes=offsets.back(),dense=nodes*stride();
  std::vector<RGB>().swap(exportDense);
  if(cfg.sparseIncident){
   IncidentGrid next;next.mask.assign(nodes,0);next.base.resize(nodes+1);
   for(auto& c:cache)for(auto k:c.coefficients.keys){if(k>=dense)throw std::logic_error("key range");next.mask[k/stride()]|=uint16_t(1u<<(k%stride()));}
   for(size_t i=0;i<nodes;++i)next.base[i+1]=next.base[i]+pop16(next.mask[i]);
   // Dense fallback when the exact compact representation would cost more.
   size_t n=next.base.back();if(next.mask.capacity()*sizeof(uint16_t)+next.base.capacity()*sizeof(uint32_t)+n*sizeof(RGB)<dense*sizeof(RGB)){
    next.values.assign(n,{});sparse=std::move(next);std::vector<RGB>().swap(out);
   }else{sparse.clear();out.assign(dense,{});}
  }else {sparse.clear();out.assign(dense,{});}
  for(unsigned i=0;i<src.size();i++)for(size_t j=0;j<cache[i].coefficients.size();j++){
   auto& c=cache[i].coefficients;auto k=c.keys[j];addAt(k,c.value(j).mul(src[i].flux));}
 }'''
assert old in s;s=s.replace(old,new)
s=s.replace('out[k]=out[k]+c.value(j).mul(delta);','addAt(k,c.value(j).mul(delta));')
s=s.replace('RGB a=out[key(panel,x,y,branch)];','RGB a=valueAt(key(panel,x,y,branch));').replace('a+out[key(panel,x,y,branch,1)]','a+valueAt(key(panel,x,y,branch,1))')
s=s.replace('return out[key(panel,x,y,branch,side)];','return valueAt(key(panel,x,y,branch,side));')
old=''' const std::vector<RGB>& output(uint64_t g)const{if(!isReady(g))throw std::logic_error("stale");return out;}'''
new=''' // Scalar queries never allocate a dense array. Existing dense inspection API
 // remains available, explicitly materializing a debug export in sparse mode.
 // Field mutation and output()/releaseDenseExport() must be externally serialized,
 // as for the prior mutable Field. Immutable camera snapshots need no export.
 bool sparseIncident(uint64_t g)const{if(!isReady(g))throw std::logic_error("stale");return cfg.sparseIncident;}
 bool packedIncident(uint64_t g)const{if(!isReady(g))throw std::logic_error("stale");return sparse.active();}
 size_t incidentBytes(uint64_t g)const{if(!isReady(g))throw std::logic_error("stale");return sparse.bytes()+out.capacity()*sizeof(RGB)+exportDense.capacity()*sizeof(RGB);}
 size_t debugExportBytes(uint64_t g)const{if(!isReady(g))throw std::logic_error("stale");return exportDense.capacity()*sizeof(RGB);}
 size_t activeIncidentRecords(uint64_t g)const{if(!isReady(g))throw std::logic_error("stale");return sparse.active()?sparse.values.size():out.size();}
 void releaseDenseExport(uint64_t g)const{if(!isReady(g))throw std::logic_error("stale");std::vector<RGB>().swap(exportDense);}
 const std::vector<RGB>& output(uint64_t g)const{
  if(!isReady(g))throw std::logic_error("stale");if(!sparse.active())return out;
  if(exportDense.empty()){
   exportDense.assign(size_t(offsets.back())*stride(),{});
   for(uint32_t k=0;k<exportDense.size();++k)exportDense[k]=sparse.get(k,stride());
  }return exportDense;
 }'''
assert old in s;s=s.replace(old,new);P.joinpath('luminar-unified.hpp').write_text(s)
s=Path('/tmp/rugid-dlt-sided-0645/luminar-view.hpp').read_text()
old=''' std::vector<std::vector<RGB>> incident_,reverse_; bool sided_=false; // exact node irradiance / pi, combined once'''
new=''' // Per-panel-side node store; unlit sides remain empty. For partially lit
 // sides, keep a 64-node rank mask only if its exact packed cost is lower.
 struct Nodes {
  std::vector<RGB> dense,values;
  std::vector<uint64_t> mask;
  std::vector<uint32_t> base;
  static unsigned pop64(uint64_t x){return pop16(uint32_t(x)&65535u)+pop16(uint32_t(x>>16)&65535u)+pop16(uint32_t(x>>32)&65535u)+pop16(uint32_t(x>>48)&65535u);}
  RGB get(size_t k)const{if(!mask.empty()){uint64_t m=mask[k/64],bit=uint64_t(1)<<(k%64);return (m&bit)?values[base[k/64]+pop64(m&(bit-1))]:RGB{};}return dense.empty()?RGB{}:dense[k];}
  void pack(){
   if(dense.empty())return;const size_t blocks=(dense.size()+63)/64;
   std::vector<uint64_t> m(blocks);std::vector<uint32_t> b(blocks+1);
   for(size_t i=0;i<dense.size();++i)if(dense[i].peak()>0)m[i/64]|=uint64_t(1)<<(i%64);
   for(size_t i=0;i<blocks;++i)b[i+1]=b[i]+pop64(m[i]);
   if(m.capacity()*8+b.capacity()*4+size_t(b.back())*sizeof(RGB)>=dense.size()*sizeof(RGB))return;
   values.reserve(b.back());for(auto&x:dense)if(x.peak()>0)values.push_back(x);
   mask=std::move(m);base=std::move(b);std::vector<RGB>().swap(dense);
  }
  size_t bytes()const{return dense.size()*sizeof(RGB)+values.capacity()*sizeof(RGB)+mask.capacity()*8+base.capacity()*4;}
  bool packed()const{return !mask.empty();}
 };
 std::vector<Nodes> incident_,reverse_; bool sided_=false; // exact node irradiance / pi, combined once'''
assert old in s;s=s.replace(old,new)
s=s.replace('const auto& data=(sided_&&side?reverse_:incident_)[p];if(data.empty())return {};','const auto& data=(sided_&&side?reverse_:incident_)[p];')
s=s.replace('data[(y+j)*(N+1)+x+i]','data.get((y+j)*(N+1)+x+i)')
s=s.replace('unsigned side,std::vector<RGB>& data','unsigned side,Nodes& data')
s=s.replace('data.push_back(E);cap_','data.dense.push_back(E);cap_')
s=s.replace('if(sided_&&!any)std::vector<RGB>().swap(data);','if(sided_&&!any)std::vector<RGB>().swap(data.dense);else if(f.sparseIncident(g))data.pack();')
s=s.replace('n+=a.size()*sizeof(RGB)','n+=a.bytes()')
s=s.replace(' double bound()const{return cap_;}',' double bound()const{return cap_;}\n size_t packedSides()const{size_t n=0;for(auto&a:incident_)n+=a.packed();for(auto&a:reverse_)n+=a.packed();return n;}')
P.joinpath('luminar-view.hpp').write_text(s)
