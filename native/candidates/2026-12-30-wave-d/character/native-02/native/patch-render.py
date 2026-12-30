"""Isolated Frame graphics probe: independent optical UV; no game logic changes."""
from pathlib import Path
import sys
src=Path(sys.argv[1]);out=Path(sys.argv[2]);s=src.read_text()
def sub(a,b):
 global s
 assert s.count(a)==1,(a,s.count(a));s=s.replace(a,b)
sub(' V p;float u,v;V l;\n Point interpolate(const Point&b,float t)const{return {lerp(p,b.p,t),mix(u,b.u,t),mix(v,b.v,t),lerp(l,b.l,t)};}', ' V p;float u,v;V l;float opticalU=0,opticalV=0;bool opticalUV=false;\n Point interpolate(const Point&b,float t)const{return {lerp(p,b.p,t),mix(u,b.u,t),mix(v,b.v,t),lerp(l,b.l,t),mix(opticalU,b.opticalU,t),mix(opticalV,b.opticalV,t),opticalUV&&b.opticalUV};}')
sub(' bool useHumanTexmat=false;',' bool useHumanTexmat=false;\n std::vector<uint8_t> characterUVProbeMask; // only allocated by the isolated art fixture')
sub('a.u*=k;a.v*=k;a.l=a.l*k;return a;','a.u*=k;a.v*=k;a.l=a.l*k;if(a.opticalUV){a.opticalU*=k;a.opticalV*=k;}return a;')
sub('   const auto material=role!=teef_furniture::Role::None?texmatTerms(a,b,c,int(page)):', '   const bool optical=humanTexmatActive()&&teef_human::surface(tex)&&a.opticalUV&&b.opticalUV&&c.opticalUV;\n   Point oa=a,ob=b,oc=c;if(optical){oa.u=a.opticalU;oa.v=a.opticalV;ob.u=b.opticalU;ob.v=b.opticalV;oc.u=c.opticalU;oc.v=c.opticalV;}\n   const auto material=optical?texmatTerms(oa,ob,oc,tex):role!=teef_furniture::Role::None?texmatTerms(a,b,c,int(page)):')
sub('   float clayUy=0.f,clayVy=0.f,clayZy=0.f;', '   const bool optical=a.opticalUV&&b.opticalUV&&c.opticalUV&&humanTexmatActive()&&teef_human::surface(t.tex);\n   float optUy=0.f,optVy=0.f;\n   float clayUy=0.f,clayVy=0.f,clayZy=0.f;')
sub('clayUy=gy(a.u,b.u,c.u);clayVy=gy(a.v,b.v,c.v);clayZy=gy(a.p.z,b.p.z,c.p.z);','clayUy=gy(a.u,b.u,c.u);clayVy=gy(a.v,b.v,c.v);clayZy=gy(a.p.z,b.p.z,c.p.z);if(optical){optUy=gy(a.opticalU,b.opticalU,c.opticalU);optVy=gy(a.opticalV,b.opticalV,c.opticalV);}')
sub('            rgb0=finishHumanTexmat(rgb0,t.material,t.tex,tu,tv,max(hypotf(ux,vx),hypotf(uy,vy)),lo/lines);','            if(optical){const float du2=(r.opticalU-l.opticalU)*inv,dv2=(r.opticalV-l.opticalV)*inv;const float ou=(l.opticalU+du2*f)*depthM,ov=(l.opticalV+dv2*f)*depthM;const float ox=(du2-ou*dz)*depthM,oy=(dv2-ov*dz)*depthM,py=(optUy-ou*clayZy)*depthM,qy=(optVy-ov*clayZy)*depthM;rgb0=finishHumanTexmat(rgb0,t.material,t.tex,ou,ov,max(hypotf(ox,oy),hypotf(py,qy)),lo/lines);}\n            else rgb0=finishHumanTexmat(rgb0,t.material,t.tex,tu,tv,max(hypotf(ux,vx),hypotf(uy,vy)),lo/lines);')
sub('       if(!brixtonEmission.empty())brixtonEmission[i]=0;image[i]=scenePixel(pack(lerp(brixtonShade(rgb0,world,t.normal,lo/lines),haze,fog)));depth[i]=z;\n', '       if(!characterUVProbeMask.empty()) characterUVProbeMask[i]=uint8_t(t.a.opticalUV&&t.b.opticalUV&&t.c.opticalUV);\n       if(!brixtonEmission.empty())brixtonEmission[i]=0;image[i]=scenePixel(pack(lerp(brixtonShade(rgb0,world,t.normal,lo/lines),haze,fog)));depth[i]=z;\n')
out.write_text(s)
