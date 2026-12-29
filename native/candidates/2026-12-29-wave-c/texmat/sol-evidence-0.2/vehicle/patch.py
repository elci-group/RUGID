from pathlib import Path
D=Path('/tmp/sol-mustang/patch')
def amend(p,pairs):
 p=D/p;s=p.read_text()
 for a,b in pairs:
  assert s.count(a)==1,(a,s.count(a))
  s=s.replace(a,b)
 p.write_text(s)
amend('layered-vehicle-texmat.hpp',[
 ('LampBMW=7926 }','LampBMW=7926, LampMustangProxy=7927 }'),
 ('LampBMW=13 }','LampBMW=13, LampMustang=14 }'),
 ('struct Stack {','constexpr Material lampMustang{MaterialID::LampMustangProxy,1.52,.0025,{5.,5.,5.},.12};\nstruct Stack {'),
 (' case Profile::LampBMW:return {{lampBMW,{},{},{}},1};',' case Profile::LampBMW:return {{lampBMW,{},{},{}},1};\n case Profile::LampMustang:return {{lampMustang,{},{},{}},1};')])
amend('render-piccadilly.hpp',[('VEHICLE_GLASS_LAST=167','VEHICLE_GLASS_LAST=168'),
 ('Result,N+1>,28>a','Result,N+1>,30>a'),('p<28;p++','p<30;p++'),('Profile(p%14)','Profile(p%15)'),('if(p>=14)','if(p>=15)'),('reverse?14:0','reverse?15:0')])
amend('multifleet.hpp',[
 ('#include "sol-lens-owners.hpp"','#include "sol-lens-owners.hpp"\n#include "mustang-front-optic.hpp"'),
 ('bool lensRepair=true;','bool lensRepair=true;bool mustangFrontTrusted=false,mustangFrontOptic=false;\n#ifdef MUSTANG_PROBE\n bool omitFrontProbe=false;\n#endif\n'),
 ('  f.lensOwner=sol_lens::find(name);','  f.mustangFrontTrusted=name=="Mustang"&&mustang_front::validate(f.faces,crc);f.mustangFrontOptic=mustang_front::enabled()&&f.mustangFrontTrusted;\n  f.lensOwner=sol_lens::find(name);'),
 ('   if(lensRepair&&f.vehicleGlassEnabled&&sol_lens::contains(lensOwner,faceIndex))','   const bool activeFront=mustangFrontTrusted&&mustangFrontOptic&&f.vehicleGlassEnabled&&mustang_front::contains(faceIndex);\n#ifdef MUSTANG_PROBE\n   if(activeFront&&omitFrontProbe)continue;\n#endif\n   if(activeFront)tex=Frame::vehicleGlassTex(vehicle_texmat::Profile::LampMustang);\n   else if(lensRepair&&f.vehicleGlassEnabled&&sol_lens::contains(lensOwner,faceIndex))'),
 ('   if(t.lamp>=2&&t.lamp<=9){','   if(!activeFront&&t.lamp>=2&&t.lamp<=9){')])
