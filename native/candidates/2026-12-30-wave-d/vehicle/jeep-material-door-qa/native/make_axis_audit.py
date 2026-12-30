from pathlib import Path
R=Path(__file__).resolve().parent;d=R/'axis-qa';d.mkdir(exist_ok=True);s=(R/'adapter/multifleet.hpp').read_text();k='   V n=cross(p[1]-p[0],p[2]-p[0]).normal();';assert s.count(k)==1;(d/'multifleet.hpp').write_text(s.replace(k,'   if(jpSourceVerified)observeAxis(size_t(&t-faces.data()),t.wheel,p);\n'+k))
