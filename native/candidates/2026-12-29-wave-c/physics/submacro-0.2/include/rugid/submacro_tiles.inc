// Private World member; included inside class, after the oracle's flux law.
// Slabs exist only for tiles touching a submitted disturbance or its valid
// one-face halo. A dirty key is copied once, not once per incident face.
struct FastReport {std::size_t active=0,edges=0,moved=0;};
FastReport solveTiles(States& work,Pool& pool,Limits lim)const {
 constexpr unsigned N=512;
 struct Slab{
   Key loc;Profile p;std::array<State,N> old{},change{};
   std::array<unsigned char,N> dirty{};
   std::array<int,6> next{{-2,-2,-2,-2,-2,-2}};
   Slab(Key k,Profile q):loc(k),p(q){old.fill(base(p));}
 };
 struct Face{unsigned a,b;};
 std::deque<Slab> slabs;std::map<Key,int> ids;
 auto get=[&](Key k)->int {
   auto it=ids.lower_bound(k);if(it!=ids.end()&&it->first==k)return it->second;
   auto p=tiles_.find(k);if(p==tiles_.end())return -1;
   if(slabs.size()>=lim.scratchTiles)throw BudgetExceeded("active tile scratch budget");
   int j=int(slabs.size());slabs.emplace_back(k,p->second);ids.emplace_hint(it,k,j);return j;
 };
 auto local=[](Key c,Key t){return unsigned((c.x-t.x*8)*64+(c.y-t.y*8)*8+c.z-t.z*8);};
 std::vector<unsigned> seeds;seeds.reserve(work.size());
 for(const auto& s:work){auto t=tile(s.first);unsigned j=unsigned(get(t)),i=local(s.first,t);auto& b=slabs[j];b.old[i]=s.second;b.dirty[i]=1;seeds.push_back(j*N+i);}
 std::vector<Face> faces;
 faces.reserve(std::min<std::size_t>(lim.edges,work.size()*3));
 // Negative faces of two dirty cells are emitted by the lower endpoint only.
 // A clean neighbour may own the lower endpoint and is never itself a seed.
 for(unsigned a:seeds){
   unsigned j=a/N,i=a%N;auto& b=slabs[j];
   const int axis[3]={int(i/64),int(i/8%8),int(i%8)},strides[3]={64,8,1};
   for(int d=0;d<6;++d){
     int ax=d/2,sign=(d%2)?-1:1,to=axis[ax]+sign,dest=int(j),v=int(i)+sign*strides[ax];
     if(to<0||to>7){
       int& id=b.next[d];if(id==-2)id=get(plus(b.loc,dirs[d]));dest=id;if(dest<0)continue;
       v-=sign*8*strides[ax];
     }
     if(sign<0&&slabs[dest].dirty[unsigned(v)])continue;
     unsigned z=unsigned(dest)*N+unsigned(v);
     if(faces.size()==lim.edges)throw BudgetExceeded("edge budget");
     faces.push_back(sign>0?Face{a,z}:Face{z,a});
   }
 }
 std::vector<Flux> out(faces.size());
 pool.run(faces.size(),[&](std::size_t a,std::size_t b,unsigned){
   for(;a<b;++a){auto e=faces[a];auto& A=slabs[e.a/N];auto& B=slabs[e.b/N];out[a]=flux(A.p,A.old[e.a%N],B.p,B.old[e.b%N]);}
 });
 // Bounded indexed sparse reduction. No synchronised scatter in workers.
 // Exactly opposite signed contributions for a sealed or a heterogeneous seam.
 std::size_t moved=0;
 for(std::size_t i=0;i<faces.size();++i){auto f=out[i];if(!f.water&&!f.energy)continue;++moved;
   auto e=faces[i];auto& a=slabs[e.a/N].change[e.a%N];auto& b=slabs[e.b/N].change[e.b%N];
   a.water-=f.water;b.water+=f.water;a.E-=f.energy;b.E+=f.energy;
 } // Per-cell sums: <=6 bounded faces, |E| far below int64 limits for any valid Profile.
 I m=0,E=0;
 for(const auto& b:slabs)for(unsigned i=0;i<N;++i){
   auto d=b.change[i];if(!d.water&&!d.E)continue;
   State s{checkedAdd(b.old[i].water,d.water),checkedAdd(b.old[i].E,d.E)};
   if(!valid(b.p,s))throw std::domain_error("state outside material bounds");
   auto k=cell(b.loc,int(i/64),int(i/8%8),int(i%8));
   if(s==base(b.p))work.erase(k);else work[k]=s;
   m=checkedAdd(m,d.water);E=checkedAdd(E,d.E);
 }
 if(m||E)throw std::logic_error("nonconservative tile reduction");
 return {slabs.size(),faces.size(),moved};
}
