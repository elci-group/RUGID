from parts import *
import zlib,struct
from PIL import Image
D,gg=load();imgs={}
for n in ['CoverWheelMat','LightFrontMat','LightBackMat']:
 imgs[n]=Image.open(next((ROOT/'work/textures').glob('*'+n+'_BaseColor.jpg'))).convert('RGB')
imgs['plate']=Image.open(next((ROOT/'work/textures').glob('*LicensePlate*'))).convert('RGB')
b=bytearray();mask=bytearray(); role={0:83,1:83,2:83,3:83,4:78,5:81,6:81,7:79,8:83,9:83,10:81,11:83,12:79,13:84,14:83,15:81,16:80};pig={0:(65,65,68),2:(124,132,139),4:(136,45,48),5:(175,179,184),6:(153,160,166),7:(83,115,116),8:(35,36,39),9:(61,65,69),10:(168,170,174),11:(52,55,56),12:(83,115,116),14:(36,36,36),16:(36,37,37)};sums=collections.Counter()
for k,g,t,lo,hi,a,f,mi in gg:
 for j in t:
  ids=f[j]; xyz=[a['POSITION'][i] for i in ids];uv=[a['TEXCOORD_0'][i] for i in ids];mid=[sum(v[q] for v in xyz)/3 for q in range(3)]; wheel=(1 if mid[0]>0 else 2)+(2 if mid[2]>0 else 0) if k in (15,16) else 0;lamp=(4 if k==3 else 2)+(mid[2]>0) if k in (1,3) else 0; key={15:'CoverWheelMat',3:'LightBackMat',1:'LightFrontMat',13:'plate'}.get(k)
  if key:
   im=imgs[key];tu,tv=[sum(v[q] for v in uv)/3 for q in range(2)];c=im.getpixel((int((tu%1)*im.width),int((tv%1)*im.height)))
  else:c=pig[k]
  coords=[v for i in (0,2,1) for v in (xyz[i][0],xyz[i][1],-xyz[i][2],uv[i][0],1-uv[i][1])]
  b.extend(struct.pack('<8B15f',role[k],*c,wheel,lamp,(1 if k==7 and g==6 else 2) if k in (7,12) else 0,(k|128) if k==9 and g in (0,1,13) else k,*coords));mask.append(k==4);sums[k]+=1
n=len(mask);crc=zlib.crc32(b);(ROOT/'native/AudiA2.meshz').write_bytes(struct.pack('<8sIII',b'VFLEET1',n,len(b),crc)+zlib.compress(b,9));(ROOT/'native/AudiA2.paint').write_bytes(struct.pack('<8sIII',b'VPAINT1',n,crc,zlib.crc32(mask))+mask);print(n,sum(mask),'faces; exact native paint source primitive 4. Historical native fleet glass is opaque; NOT a test of candidate transparent glazing.')
