"""Append a JEEP-only opt-in to exact historical headers; leave other cars/house glass alone."""
from pathlib import Path
import hashlib
root=Path(__file__).resolve().parent.parent
src=root/'dep/paint/src';dst=root/'native/adapter';dst.mkdir(exist_ok=True)
def pin(n,h):
 s=(src/n).read_bytes();assert hashlib.sha256(s).hexdigest()==h;return s.decode()
def rep(s,a,b):
 assert s.count(a)==1,(a,s.count(a));return s.replace(a,b)
s=pin('render-piccadilly.hpp','6ff124cb25c6f2330cb362aa95f1ff9aeff863f52d06358abdfb079bbf3527d2')
s=rep(s,' bool useBlenderSurveys=', ''' bool jpGlass=true,jpDropFilm=false,jpSkipGlass=false,jpCabinMarker=false;
 std::vector<uint8_t> jpPaneTouched,jpFilmSeen; std::array<uint64_t,1440> jpLaminated{},jpTempered{};
 static constexpr int JEEP_LAMINATED=157,JEEP_TEMPERED=158;
 bool jpPane(int m)const{return m==JEEP_LAMINATED||m==JEEP_TEMPERED;}
 bool useBlenderSurveys=''')
s=rep(s,'(brixtonMode||t.tex==CAR_PAINT_GLOSS','(jpPane(t.tex)||brixtonMode||t.tex==CAR_PAINT_GLOSS')
s=rep(s,'       if(!paintVisible.empty())paintVisible[i]=0;', '''       if(jpPane(t.tex)){
         // Single straight-through path: actual opaque scene behind this pane. No invented interior texture.
         // Planar optical stack: angular Fresnel, Snell path length and Beer-Lambert absorption, linear RGB.
         // Secondary internal reflections and scene-reflection rays are not traced by this host path.
         V view=(eye-world).normal(); float c=clamp(fabsf(view.dot(t.normal)),.0001f,1.f);
         const float s2=1.f-c*c,ng=1.52f,np=1.48f,cg=sqrtf(max(0.f,1.f-s2/(ng*ng))),cp=sqrtf(max(0.f,1.f-s2/(np*np)));
         auto fres=[](float a,float ca,float b,float cb){float s=(a*ca-b*cb)/(a*ca+b*cb),p=(b*ca-a*cb)/(b*ca+a*cb);return .5f*(s*s+p*p);};
         float af=fres(1.f,c,ng,cg),pg=fres(ng,cg,np,cp);bool lam=t.tex==JEEP_LAMINATED;
         float nf=1.49f, cf=sqrtf(max(0.f,1.f-s2/(nf*nf))),gf=fres(ng,cg,nf,cf),fa=fres(nf,cf,1.f,c);
         float tt=lam?(1-af)*(1-af)*(1-pg)*(1-pg):(1-af)*(1-gf)*(1-fa),refl=1.f-tt;
         float tg=(lam?.004f:.003775f)/cg, ti=lam?.00075f/cp:0.f,tf=lam?0.f:.000025f/cf;
         if(!lam){if(!jpFilmSeen.empty())jpFilmSeen[i]=1;if(jpDropFilm){tt=(1-af)*(1-af);refl=1-tt;tg=.0038f/cg;tf=0;}}
         const auto* smp=texmatBank.sample(79,(l.u+du*f)*depthM,(l.v+dv*f)*depthM,0);
         float rough=smp?smp[2]/255.f:.12f;
         V rv=t.normal*(2.f*view.dot(t.normal))-view;
         V sky=cycleAmbient*(.45f+.42f*clamp(rv.y*.5f+.5f));
         sky=sky+cycleSunTint*powf(max(0.f,rv.dot(cycleSunDir)),max(8.f,96.f*(1-rough)));
         V back=pix(image[i]);
         auto ch=[&](float v,float light,float ag,float ai,float ac){float T=tt*expf(-ag*tg-ai*ti-ac*tf);float L=dltLinear(v)*T+clamp(light,0.f,1.f)*refl;return float(255.*texmat_dlt::linearDisplay(clamp(L,0.f,1.f)));};
         image[i]=scenePixel(pack(V{ch(back.x,sky.x,11.f,3.f,750.f),ch(back.y,sky.y,3.f,1.f,220.f),ch(back.z,sky.z,6.f,2.f,390.f)}));
         ++(lam?jpLaminated:jpTempered)[lo/lines];if(smp)++texmatShaded[lo/lines];if(!jpPaneTouched.empty())jpPaneTouched[i]=1;continue;
       }
       if(!paintVisible.empty())paintVisible[i]=0;''')
s=rep(s,'if(tris[i].tex==BRIXTON_GLASS)glass.push_back(i);','if(tris[i].tex==BRIXTON_GLASS||jpPane(tris[i].tex))glass.push_back(i);');(dst/'render-piccadilly.hpp').write_text(s)
s=pin('multifleet.hpp','5e04acc6e48cf50000a065e6ea2a00d62a8ad764aa2320ff1a78dd27c82a28e1')
s=rep(s,' std::string name;', ' bool jpSourceVerified=false; std::string name;')
s=rep(s,'{f.name=name;f.extent=', '{f.jpSourceVerified=false;f.name=name;f.extent=')
s=rep(s,'  std::vector<unsigned char>raw;', '  if(name=="JeepWrangler"&&(n!=19453u||len!=1322804u||crc!=715887046u))return false;\n  std::vector<unsigned char>raw;')
s=rep(s,'   f.paint.assign(', '   if(name=="JeepWrangler"&&FleetDraw::u(mask.data()+16)!=2622389405u)return false;\n   f.paint.assign(')
s=rep(s,'  return true;', '  if(name=="JeepWrangler"&&f.paint.size()!=n)return false;f.jpSourceVerified=(name=="JeepWrangler");return true;')
s=rep(s,'for(const auto&t:faces){V p[3];','for(const auto&t:faces){if(f.jpSkipGlass&&jpSourceVerified&&name=="JeepWrangler"&&t.pad[0]&&t.role==79)continue;V p[3];')
s=rep(s,'   if(t.role==79)tex=Frame::VEHICLE_OPAQUE_GLASS;', '''   if(t.role==79)tex=Frame::VEHICLE_OPAQUE_GLASS;
   if(jpSourceVerified&&name=="JeepWrangler"&&f.jpGlass&&t.role==79&&(t.pad[0]==1||t.pad[0]==2))tex=t.pad[0]==1?Frame::JEEP_LAMINATED:Frame::JEEP_TEMPERED;
   if(jpSourceVerified&&name=="JeepWrangler"&&f.jpCabinMarker&&(t.pad[1]&128))col={251,4,192};''')
(dst/'multifleet.hpp').write_text(s)
p=(root/'native/native-test.cpp').read_text()
p=rep(p,'int main(){', 'int main(){if(const char* ex=getenv("JEEP_CHECK_LOAD")){FleetMesh z;std::array<FleetMesh::Pivot,4> pv{};const char* nm=getenv("JEEP_FIXTURE_NAME");assert(nm);bool ok=FleetMesh::load(z,nm,{3.86622047f,1.87793595f,1.90519643f},pv,false);bool exp=std::string(ex)=="1";assert(ok==exp);assert(z.jpSourceVerified==(ok&&std::string(nm)=="JeepWrangler"));std::cout<<"load="<<ok<<" verified="<<z.jpSourceVerified<<" name="<<nm<<std::endl;return 0;}')
p=rep(p,'auto a=render(&car,', 'assert(car.jpSourceVerified&&f->jpGlass);const bool defaultGl=f->jpGlass;f->jpGlass=false;auto a=render(&car,')
p=rep(p,'  f->wet=wet;', '  f->jpFilmSeen.assign(f->image.size(),0);f->jpPaneTouched.assign(f->image.size(),0);f->jpLaminated.fill(0);f->jpTempered.fill(0);f->wet=wet;')
p=p[:p.rfind('}')] + '''
 f->jpGlass=defaultGl;auto gl=render(&car,"JEEP-glass",1,0,0);auto mask=f->jpPaneTouched;auto fm=f->jpFilmSeen;
 auto lam=std::accumulate(f->jpLaminated.begin(),f->jpLaminated.end(),0ull),temp=std::accumulate(f->jpTempered.begin(),f->jpTempered.end(),0ull);
 assert(lam>0&&temp>0);ppm(*f,"native-transparent.ppm");
 f->jpDropFilm=true;auto plain=render(&car,"JEEP-clear-no-film",1,0,0);f->jpDropFilm=false;
 int film=0,filmOutside=0;for(size_t i=0;i<fm.size();++i){if(std::get<0>(gl)[i]!=std::get<0>(plain)[i]){++film;if(!fm[i])++filmOutside;}}
 assert(film>0&&filmOutside==0&&std::get<1>(plain)==std::get<1>(gl));std::cout<<"PASS film-only differential "<<film<<" changed, "<<filmOutside<<" outside film fragments, depth exact."<<std::endl;
 f->jpSkipGlass=true;auto holes=render(&car,"JEEP-no-panes",1,0,0);f->jpSkipGlass=false;
 int on=0,off=0;for(size_t i=0;i<mask.size();i++)if(std::get<0>(gl)[i]!=std::get<0>(holes)[i]) (++(mask[i]?on:off));assert(on>0&&!off);
 assert(std::get<1>(holes)==std::get<1>(gl));auto replay=render(&car,"JEEP-repeat",1,0,0);assert(replay==gl);
 f->jpCabinMarker=true;auto visible=render(&car,"JEEP-cabin-colour",1,0,0);int behind=0;
 for(size_t i=0;i<mask.size();i++)if(mask[i]&&std::get<0>(visible)[i]!=std::get<0>(gl)[i])++behind;
 assert(behind>0&&std::get<1>(gl)==std::get<1>(visible));f->jpCabinMarker=false;f->jpGlass=true;assert(render(&car,"JEEP-explicit-on",1,0,0)==gl);
 std::cout<<"PASS layered native JEEP panes: "<<on<<" through-pane pixels changed vs no panes; "<<off<<" non-pane pixels changed; identical opaque depth; "<<lam<<" windscreen / "<<temp<<" other pane writes; changing only seats reached "<<behind<<" through-pane pixels; repeat exact.\\n"; }
'''
(dst/'native-glass-test.cpp').write_text('#include <numeric>\n'+p)
