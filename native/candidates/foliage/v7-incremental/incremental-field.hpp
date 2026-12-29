#pragma once
#include <array>
#include <unordered_map>
#include <bitset>
// Exact incremental companion to unchanged V7 OpticalField. Raw sum is unsaturated uint32,
// preserving sum before clamp; prefix output remains original uint16 Q12.
struct IncrementalField {
 struct Q {uint32_t x=UINT32_MAX;uint16_t y=0,z=0;uint32_t d[4]={};
  bool same(const Q&b)const{return x==b.x&&y==b.y&&z==b.z&&std::equal(d,d+4,b.d);}
  bool valid()const{return x!=UINT32_MAX;}
 };
 struct Tile {std::unique_ptr<uint32_t[]> raw;uint32_t nonzero=0,overfull=0;std::bitset<256> dirty;std::array<uint16_t,256> prefixSat{};std::array<uint64_t,256> columnStored{};};
 std::vector<Tile> tiles;
 std::vector<Q> leaf,wood;
 uint64_t rawAllocated=0,prefixSaturation=0,stored=0,updates=0,unchanged=0,changed=0,touchedColumns=0,allocated=0,freed=0,depositSaturation=0,saturatedCells=0;
 static constexpr uint64_t cap=96ull*1024*1024;
 uint64_t bytes(const OpticalField&f)const{return f.bytes()+rawAllocated+tiles.capacity()*sizeof(Tile)+leaf.capacity()*sizeof(Q)+wood.capacity()*sizeof(Q);}
 void reset(OpticalField&f,size_t leaves,size_t woods){
  tiles.clear();tiles.resize(f.cells.size());leaf.assign(leaves,{});wood.assign(woods,{});
  rawAllocated=prefixSaturation=stored=0;assert(bytes(f)<cap);
 }
 void begin(OpticalField&f){
  f.nLeaf=f.nWood=f.overflows=f.saturations=f.depositQ=f.storedQ=0;f.projectedArea=f.opticalArea=0;
  updates=unchanged=changed=touchedColumns=allocated=freed=depositSaturation=saturatedCells=0;
 }
 struct QuantEval {Q q;double area=0,optical=0;uint32_t total=0;bool overflow=false;};
 QuantEval quantPure(const OpticalField&f,V p,float area,float extinction)const{
  QuantEval e;
  auto c=f.project(p);float x=(c.x-f.x0)/f.q-.5f,y=(c.y-f.y0)/f.q-.5f,z=(c.z-f.z0)/f.dz;
  int ix=int(std::floor(x)),iy=int(std::floor(y)),iz=int(std::floor(z));
  if(ix<0||iy<0||iz<0||ix+1>=int(f.W)||iy+1>=int(f.H)||iz>=int(f.D)){e.overflow=true;return e;}
  if(iy>=65535||iz>=65535)throw std::range_error("incremental quantized address exceeds 16-bit Y/Z");
  double scale=double(f.ref)/c.z;double A=std::max(0.,double(area)*scale*scale*(p-f.sun).length()/c.z),tau=A*extinction/(f.q*f.q)*OpticalField::Q;
  if(!std::isfinite(tau)||tau>1e9)throw std::range_error("nonfinite optical contribution");
  e.area=A;e.optical=A*extinction;
  unsigned total=unsigned(std::llround(tau));e.total=total;if(!total)return e;
  double fx=x-ix,fy=y-iy,w[4]={(1-fx)*(1-fy),fx*(1-fy),(1-fx)*fy,fx*fy},rem[4];Q&q=e.q;q.x=ix;q.y=iy;q.z=iz;unsigned base=0;
  for(unsigned j=0;j<4;j++){double v=total*w[j];q.d[j]=unsigned(std::floor(v));rem[j]=v-q.d[j];base+=q.d[j];}
  for(;base<total;base++){unsigned k=unsigned(std::max_element(rem,rem+4)-rem);q.d[k]++;rem[k]=-1;}
  return e;
 }
 Q account(OpticalField&f,const QuantEval&e,bool isLeaf){
  if(isLeaf)f.nLeaf++;else f.nWood++;
  if(e.overflow){f.overflows++;return {};}
  f.projectedArea+=e.area;f.opticalArea+=e.optical;f.depositQ+=e.total;return e.q;
 }
 Q quant(OpticalField&f,V p,float area,float extinction,bool isLeaf){return account(f,quantPure(f,p,area,extinction),isLeaf);}
 void ensureTile(OpticalField&f,size_t ti,Tile&t){
  if(t.raw)return;assert(!f.cells[ti]);uint64_t n=f.tileBytes()*3;if(bytes(f)+n>cap)throw std::length_error("incremental sparse arena cap");
  t.raw=std::make_unique<uint32_t[]>(size_t(256)*f.D);f.cells[ti]=std::make_unique<uint16_t[]>(size_t(256)*f.D);rawAllocated+=f.tileBytes()*2;f.occupied++;allocated++;
 }
 void modifyAt(Tile&t,size_t col,size_t ix,int64_t delta){
  if(!delta)return;updates++;uint32_t old=t.raw[ix];int64_t next=int64_t(old)+delta;if(next<0||next>UINT32_MAX)throw std::overflow_error("incremental raw sum overflow/underflow");
  uint32_t value=uint32_t(next);t.raw[ix]=value;t.nonzero+=(old==0&&value!=0);t.nonzero-=(old!=0&&value==0);
  t.overfull+=(old<=65535&&value>65535);t.overfull-=(old>65535&&value<=65535);t.dirty.set(col);
 }
 void modify(OpticalField&f,unsigned x,unsigned y,unsigned z,int64_t delta){
  if(!delta)return;size_t ti=f.tileidx(x,y),col=(y&15)*16+(x&15),ix=col*f.D+z;auto&t=tiles[ti];
  if(!t.raw){assert(delta>0);ensureTile(f,ti,t);}modifyAt(t,col,ix,delta);
 }
 void modifyQuad(OpticalField&f,const Q&q,const int64_t (&d)[4]){
  if(!(d[0]||d[1]||d[2]||d[3]))return;
  if((q.x&15)!=15&&(q.y&15)!=15){
   size_t ti=f.tileidx(q.x,q.y),col=(q.y&15)*16+(q.x&15),ix=col*f.D+q.z;auto&t=tiles[ti];
   if(!t.raw){assert(d[0]>=0&&d[1]>=0&&d[2]>=0&&d[3]>=0);ensureTile(f,ti,t);}
   modifyAt(t,col,ix,d[0]);modifyAt(t,col+1,ix+f.D,d[1]);modifyAt(t,col+16,ix+16*f.D,d[2]);modifyAt(t,col+17,ix+17*f.D,d[3]);
  }else for(unsigned j=0;j<4;j++)modify(f,q.x+(j&1),q.y+(j>>1),q.z,d[j]);
 }
 void update(OpticalField&f,Q&old,const Q&q){
  if(old.same(q)){unchanged++;return;}changed++;
  if(old.valid()&&q.valid()&&old.x==q.x&&old.y==q.y&&old.z==q.z){int64_t d[4];for(unsigned j=0;j<4;j++)d[j]=int64_t(q.d[j])-old.d[j];modifyQuad(f,q,d);}
  else{
   if(old.valid()){int64_t d[4];for(unsigned j=0;j<4;j++)d[j]=-int64_t(old.d[j]);modifyQuad(f,old,d);}
   if(q.valid()){int64_t d[4];for(unsigned j=0;j<4;j++)d[j]=q.d[j];modifyQuad(f,q,d);}
  }
  old=q;
 }
 // Prefix saturation count is maintained exactly per column; for deposition count only
 // overfull raw cells require ordered replay. No loss of excess mass before final clamp.
 void finish(OpticalField&f){
  for(size_t ti=0;ti<tiles.size();ti++){auto&t=tiles[ti];if(!t.raw)continue;auto dst=f.cells[ti].get();
   if(!t.nonzero){for(auto s:t.prefixSat)prefixSaturation-=s;for(auto s:t.columnStored)stored-=s;t.columnStored.fill(0);assert(!t.overfull);t.raw.reset();f.cells[ti].reset();t.dirty.reset();t.prefixSat.fill(0);rawAllocated-=f.tileBytes()*2;f.occupied--;freed++;continue;}
   for(unsigned col=0;col<256;col++)if(t.dirty.test(col)){touchedColumns++;size_t k=size_t(col)*f.D;unsigned p=0,sat=0;uint64_t colsum=0;
    for(unsigned z=0;z<f.D;z++){unsigned raw=std::min(t.raw[k+z],65535u);colsum+=raw;unsigned sum=p+raw;sat+=(z!=0&&sum>65535);p=std::min(sum,65535u);dst[k+z]=uint16_t(p);}
    stored-=t.columnStored[col];stored+=colsum;t.columnStored[col]=colsum;prefixSaturation-=t.prefixSat[col];prefixSaturation+=sat;t.prefixSat[col]=uint16_t(sat);
   }t.dirty.reset();
  }
  f.storedQ=stored;
  // Original sequential clamping is commutative for the final raw cells but not for the
  // diagnostic 'events through saturation'. Recalculate that counter in exact prior order.
  std::unordered_map<uint64_t,uint32_t> cumulative;
  auto replay=[&](const Q&q){if(!q.valid())return;if((q.x&15)!=15&&(q.y&15)!=15&&!tiles[f.tileidx(q.x,q.y)].overfull)return;for(unsigned j=0;j<4;j++)if(q.d[j]){
   unsigned x=q.x+(j&1),y=q.y+(j>>1),z=q.z;size_t ti=f.tileidx(x,y),ix=f.idx(x,y,z);auto&t=tiles[ti];assert(t.raw);
   if(!t.overfull||t.raw[ix]<=65535)continue;uint64_t key=uint64_t(ti)*256*f.D+ix;auto& total=cumulative[key];unsigned sum=std::min(total,65535u)+q.d[j];depositSaturation+=sum>65535;total+=q.d[j];}
  };
  // If total deposited equals sum of clamped cells, no raw saturation exists at all.
  if(f.depositQ!=stored){for(auto&q:wood)replay(q);for(auto&q:leaf)replay(q);for(auto& p:cumulative)assert(p.second>65535);saturatedCells=cumulative.size();}
  f.saturations=prefixSaturation+depositSaturation;
 }
};
