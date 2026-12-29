from pathlib import Path
import os
C=Path(os.environ.get('C3_ROOT','/tmp/car1000-wave03-stock'));D=Path(__file__).resolve().parent
def edit(f,pairs):
 text=(C/'native/adapter'/f).read_text()
 for old,new in pairs:
  assert text.count(old)==1,(f,old,text.count(old));text=text.replace(old,new)
 (D/'patch'/f).write_text(text)
edit('render-piccadilly.hpp',[
 ('#pragma once','#pragma once\n#include "c3-headlens.hpp"'),
 (' bool c3Glass=false,c3SkipGlass=false,c3CabinMarker=false;', ''' bool c3Glass=false,c3SkipGlass=false,c3CabinMarker=false;
 #ifdef SOL_C3_PROBE
 bool c3SkipHeadLens=false;
 #endif
 std::vector<uint8_t> c3HeadLensTouched;std::array<uint64_t,1440> c3HeadLensWrites{};'''),
 ('static constexpr int C3_LAMINATED=157,C3_TEMPERED=158;','static constexpr int C3_LAMINATED=157,C3_TEMPERED=158,C3_HEAD_LENS=159;'),
 ('return m==C3_LAMINATED||m==C3_TEMPERED;','return m==C3_LAMINATED||m==C3_TEMPERED||m==C3_HEAD_LENS;'),
 ('       if(c3Pane(t.tex)){','''       if(t.tex==C3_HEAD_LENS){
         // Resolve actual opaque backing already in the same pixel. The optical
         // shell is nonemissive, owns no depth, uses the exact retained UV mesh.
         V view=(eye-world).normal(),rv=t.normal*(2.f*view.dot(t.normal))-view;
         const float c=fabsf(view.dot(t.normal));
         V env=cycleAmbient*(.45f+.42f*clamp(rv.y*.5f+.5f));
         env=env+cycleSunTint*powf(max(0.f,rv.dot(cycleSunDir)),96.f*(1.f-c3_head_lens::roughness));
         V back=pix(image[i]);
         auto ch=[&](float behind,float light,float bulk){
          auto p=c3_head_lens::stack(c,bulk);
          const float L=dltLinear(behind)*p.transmission+clamp(light,0.f,1.f)*p.reflection;
          return float(255.*texmat_dlt::linearDisplay(clamp(L,0.f,1.f)));
         };
         image[i]=scenePixel(pack(V{ch(back.x,env.x,4.f),ch(back.y,env.y,2.f),ch(back.z,env.z,1.f)}));
         ++c3HeadLensWrites[lo/lines];if(!c3HeadLensTouched.empty())c3HeadLensTouched[i]=1;continue;
       }
       if(c3Pane(t.tex)){''')])
edit('multifleet.hpp',[
 ('#include <zlib.h>','#include <zlib.h>\n#include "c3-headlens.hpp"'),
 ('bool two=false;','bool two=false,c3HeadLensTrusted=false,c3HeadLens=false;'),
 ('  // Sidecar references', '''  f.c3HeadLensTrusted=name=="CitroenC3"&&c3_head_lens::validate(f.faces,crc);
  f.c3HeadLens=f.c3HeadLensTrusted&&c3_head_lens::enabled();
  // Sidecar references'''),
 ('   if(t.role==79)tex=Frame::VEHICLE_OPAQUE_GLASS;','''   const bool activeHeadLens=c3HeadLensTrusted&&c3HeadLens&&f.texmatActive()&&c3_head_lens::aperture(size_t(&t-faces.data()));
#ifdef SOL_C3_PROBE
   if(activeHeadLens&&f.c3SkipHeadLens)continue;
#endif
   if(activeHeadLens)tex=Frame::C3_HEAD_LENS;
   if(t.role==79)tex=Frame::VEHICLE_OPAQUE_GLASS;''')])
