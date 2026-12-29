#!/usr/bin/env bash
set -euo pipefail
A=/tmp/layered-vehicle-glass;P=/tmp/picc-cycle
W=$(mktemp -d /dev/shm/vehicle-glass-fleet.XXXXXX);trap 'rm -rf "$W"' EXIT
cd "$P"
TEEF_TEXMAT=1 TEEF_TEXMAT_BANK=/tmp/teef-fullstack-1601/fullstack-bank.bin "$A/proof/native-probe" "$W" > "$A/proof/native.log" 2>&1
python - "$W" "$A" <<'PY'
import sys
from PIL import Image,ImageDraw,ImageFont
from pathlib import Path
p=Path(sys.argv[1]);o=Path(sys.argv[2])/'proof';names=['MINI','Prius','Tesla','TX','Bus','Truck'];out=Image.new('RGB',(960,6*276+54),'#13202a');d=ImageDraw.Draw(out);font=lambda n:ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf',n)
d.text((10,8),'Actual native layered vehicle TexMat — shared P01–P09 profiles',fill='white',font=font(20))
d.text((12,34),'Legacy opaque window',fill='#ced9df',font=font(14));d.text((492,34),'Layered transmissive window',fill='#ced9df',font=font(14))
for i,name in enumerate(names):
 for j,mode in enumerate(['old','new']):
  q=p/f'{name}-{mode}.ppm';im=Image.open(q).resize((470,264));out.paste(im,(j*480+5,i*276+54));d.text((j*480+12,i*276+58),name,fill='white',font=font(17))
out.save(o/'native-review.jpg',quality=91);out.thumbnail((840,1100));out.save(o/'native-review-small.jpg',quality=87)
for n in ('cards-trans','cards-blocked'):Image.open(p/(n+'.ppm')).save(o/(n+'.jpg'),quality=92)
PY
