from pathlib import Path
R=Path(__file__).resolve().parent;dst=R/'optic-adapter';dst.mkdir(exist_ok=True)
def replace(s,a,b):
 assert s.count(a)==1,(a,s.count(a));return s.replace(a,b)
s=(R/'adapter/render-piccadilly.hpp').read_text()
s=replace(s,' bool jpGlass=true', ''' bool jpInspectOptics=false;std::vector<uint8_t> jpLampMask,jpCoverMask;
 bool jpLamp(int t)const{return t>=160&&t<=164;}
 bool jpGlass=true''')
s=s.replace('V world=(jpPane(t.tex)','V world=(jpLamp(t.tex)||jpPane(t.tex)')
s=replace(s,'       if(jpPane(t.tex)){','''       if(jpInspectOptics&&!jpLamp(t.tex)&&!jpPane(t.tex)){jpLampMask[i]=0;jpCoverMask[i]=0;}
       if(jpLamp(t.tex)){
         // Propagate real source reflector facet normals. The synthetic studio field is view
         // dependent; this is not a measured BRDF, live ray-traced environment or beam pattern.
         V view=(eye-world).normal(),N=t.normal,H=(view+cycleSunDir).normal(),rv=N*(2.f*view.dot(N))-view;
         float c=clamp(fabsf(view.dot(N)),0.001f,1.f);
         const auto* smp=texmatBank.sample(t.tex==164?79:81,(l.u+du*f)*depthM,(l.v+dv*f)*depthM,0);
         float rough=smp?smp[2]/255.f:.25f, h=clamp(rv.y*.5f+.5f,0.f,1.f);
         float strip=expf(-70.f*(rv.y-.42f)*(rv.y-.42f))*(.55f+.45f*rv.z);
         V env=cycleAmbient*(.07f+.33f*h+.42f*strip)+cycleSunTint*powf(max(0.f,rv.dot(cycleSunDir)),28.f+60.f*(1-rough));
         if(t.tex==164){
           // One dielectric interface per actual front/back surface. Surface normal contours come
           // from each exported facet. Straight transmission; no ray bending or horizontal image lookup.
           float eta=1.586f,ct=sqrtf(1.f-(1.f-c*c)/(eta*eta));
           float rs=(c-eta*ct)/(c+eta*ct),rp=(eta*c-ct)/(eta*c+ct),fr=.5f*(rs*rs+rp*rp);V bg=pix(image[i]);
           auto comp=[&](float enc,float e){return 255.f*float(texmat_dlt::linearDisplay(clamp((1-fr)*dltLinear(enc)+fr*clamp(e,0.f,1.f),0.f,1.f)));};
           image[i]=scenePixel(pack(V{comp(bg.x,env.x),comp(bg.y,env.y),comp(bg.z,env.z)}));jpCoverMask[i]=1;
         }else{
           float k=t.tex==160?.91f:t.tex==161?.35f:t.tex==162?.035f:.42f;
           float amb=t.tex==160?.12f:t.tex==161?.045f:t.tex==162?.012f:.08f;
           auto comp=[&](float e){return 255.f*float(texmat_dlt::linearDisplay(clamp(amb+k*e,0.f,1.f)));};image[i]=scenePixel(pack(V{comp(env.x),comp(env.y),comp(env.z)}));depth[i]=z;
         }
         if(smp)++texmatShaded[lo/lines];jpLampMask[i]=t.tex-159;continue;
       }
       if(jpPane(t.tex)){''')
s=replace(s,'if(tris[i].tex==BRIXTON_GLASS||jpPane(tris[i].tex))','if(tris[i].tex==BRIXTON_GLASS||jpPane(tris[i].tex)||tris[i].tex==164)')
(dst/'render-piccadilly.hpp').write_text(s)
