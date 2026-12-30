from pathlib import Path
s=Path('/tmp/rugid-obstacle-v013/patched/human-render.hpp').read_text()
s=s.replace('if(natural&&pose.workTask){\n  const V c=pose.workCentre','if(false){\n  const V c=pose.workCentre')
p='return Point{f.camera(pt.p),v.u,v.v,col};'
assert s.count(p)==1
s=s.replace(p,'''auto rr=human_texmat::role(mat.name);
 const bool shell=rr==human_texmat::Outfit||rr==human_texmat::Lower||rr==human_texmat::Underlayer||rr==human_texmat::Knit||rr==human_texmat::Trim;
 if(shell){float h=v.p.y;bool sleeve=(fabsf(v.p.x)>.22f&&h>1.04f);
 float stripe=sleeve?fabsf(v.p.x):h;
 bool lime=sleeve?(stripe>.395f&&stripe<.470f):(h>.302f&&h<.380f)||(h>.404f&&h<.432f)||(h>1.095f&&h<1.178f)||(h>1.355f&&h<1.420f);
 bool tape=sleeve?(stripe>.414f&&stripe<.450f):(h>.326f&&h<.353f)||(h>1.117f&&h<1.151f)||(h>1.374f&&h<1.401f);
 V dye=tape?V{237,236,210}:lime?V{205,208,71}:(rr==human_texmat::Lower||rr==human_texmat::Knit)?V{53,59,60}:V{158,123,77};
 col=dye*(.42f+.55f*day+.11f*sky)+V{7,6,4}*rim;
 }
 return Point{f.camera(pt.p),v.u,v.v,col};''')
s=s.replace('std::vector<V>*taskSurfaceAudit=nullptr;','std::vector<V>*taskSurfaceAudit=nullptr; inline std::array<std::array<V,3>,2> jacketArm;')
s=s.replace('if(leg)kneeActual[k]=','if(!leg)jacketArm[k]={origin+axis(a),origin+axis(m),origin+axis(e)}; if(leg)kneeActual[k]=')
s=s.replace('bool tape=sleeve?', 'bool tape=sleeve?').replace('V dye=tape?V{237,236,210}:lime?V{205,208,71}:(rr==human_texmat::Lower||rr==human_texmat::Knit)?V{53,59,60}:V{158,123,77};','V dye=rr==human_texmat::Lower?V{58,65,66}:V{126,98,66};')
s=s.replace('return Point{f.camera(pt.p),v.u,v.v,col};','''if(rr==human_texmat::Skin && fabsf(v.p.x)>.45f)col=V{76,66,48}*(.50f+.55f*day);
 if(rr==human_texmat::Shoes)col=V{61,59,49}*(.55f+.50f*day);
 return Point{f.camera(pt.p),v.u,v.v,col};''')
Path('human-render.hpp').write_text(s)
s=Path('/tmp/sol-merge-1515/merged/render.hpp').read_text()
pat='if((sample>>24)<102)continue;rgb0=mul(rgb0,pix(sample))*(1.f/255.f);'
assert s.count(pat)==1
s=s.replace(pat,'''if((sample>>24)<102)continue;auto role=human_texmat::role(person.mats[slot].name);
 if(role==human_texmat::Outfit||role==human_texmat::Lower||role==human_texmat::Underlayer||role==human_texmat::Knit||role==human_texmat::Trim){auto dye=pix(sample);rgb0=rgb0*(.88f+.12f*(dye.x+dye.y+dye.z)/765.f);}
 else if(role==human_texmat::Shoes)rgb0=rgb0*.88f; else rgb0=mul(rgb0,pix(sample))*(1.f/255.f);''')
Path('render.hpp').write_text(s)
