from pathlib import Path
R=Path(__file__).resolve().parents[1];p=R/'native/adapter';out=R/'native/diagnostic';out.mkdir(exist_ok=True)
hdr=(p/'render-piccadilly.hpp').read_text().replace('bool a2Glass=true','std::array<unsigned long,5> cbins{}; bool a2Glass=true')
line='if(c.p.y<0||a.p.y>=height||c.p.y-a.p.y<.04f||max(a.p.x,max(b.p.x,c.p.x))<0||min(a.p.x,min(b.p.x,c.p.x))>width)return;'
assert hdr.count(line)==1
conditions=['c.p.y<0','a.p.y>=height','c.p.y-a.p.y<.04f','max(a.p.x,max(b.p.x,c.p.x))<0','min(a.p.x,min(b.p.x,c.p.x))>width']
hdr=hdr.replace(line,' '.join(f'if({cond}){{++cbins[{i}];return;}}' for i,cond in enumerate(conditions))); (out/'render-piccadilly.hpp').write_text(hdr)
s=(p/'native-glass-test.cpp').read_text().replace(' f->a2FilmSeen.assign',' f->cbins.fill(0);f->a2FilmSeen.assign')
s=s.replace('if(mode==0&&pose==0)std::cout','if(mode==0&&pose==0){std::cout<<"BIN rejection above below thin left right:";for(auto n:f->cbins)std::cout<<" "<<n;std::cout<<"\\n";assert(p->faces.size()==f->tris.size()+std::accumulate(f->cbins.begin(),f->cbins.end(),0ul));} if(mode==0&&pose==0)std::cout')
(out/'native-bin-audit.cpp').write_text(s);(out/'multifleet.hpp').write_bytes((p/'multifleet.hpp').read_bytes())
