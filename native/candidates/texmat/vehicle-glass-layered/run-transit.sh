#!/usr/bin/env bash
set -euo pipefail
A=/tmp/layered-vehicle-glass;Z=/tmp/teef-transit-glass;W=$(mktemp -d /dev/shm/vehicle-glass-transit.XXXXXX);trap 'rm -rf "$W"' EXIT
for n in B07 B92 B23;do unzip -p "$Z/DLR-Rider-Native-Evidence.zip" "assets/$n.tri" > "$W/$n.tri";done
for n in London2026 IFS-baseline;do unzip -p "$Z/TEEF-London-Cable-Car-2026-Revision.zip" "native/$n.tri" > "$W/$n.tri";done
unzip -p "$Z/DLR-Rider-Native-Evidence.zip" assets/experimental-texmat.bin > "$W/train-bank.bin"
unzip -p "$Z/TEEF-London-Cable-Car-2026-Revision.zip" native/experimental-texmat.bin > "$W/cable-bank.bin"
(cd "$W"; sha256sum *.tri *bank.bin > "$A/proof/transit-inputs.sha256")
cd "$W"
: > "$A/proof/transit.log"
for n in B07 B92 B23 London2026 IFS-baseline;do
 b=train-bank.bin;[[ "$n" != B* ]] && b=cable-bank.bin
 TEEF_TEXMAT=1 TEEF_TEXMAT_BANK="$W/$b" "$A/proof/transit-probe" "$n" "$W/$n.tri" "$W" >> "$A/proof/transit.log" 2>&1
done
python - "$W" "$A" <<'PY'
import sys
from PIL import Image,ImageDraw,ImageFont
from pathlib import Path
p=Path(sys.argv[1]);o=Path(sys.argv[2])/'proof';names=['B07','B92','B23','London2026','IFS-baseline'];out=Image.new('RGB',(960,5*276+54),'#13202a');d=ImageDraw.Draw(out);font=lambda n:ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf',n)
d.text((10,8),'Actual native source transit glazing — layered TexMat P05 & P06',fill='white',font=font(20))
d.text((12,34),'Existing native view, P05/P06 disabled',fill='#ced9df',font=font(14));d.text((492,34),'Layered optical transport',fill='#ced9df',font=font(14))
for i,name in enumerate(names):
 for j,mode in enumerate(['old','new']):
  q=p/f'{name}-0-{mode}.ppm';im=Image.open(q).resize((470,264));out.paste(im,(j*480+5,i*276+54));d.text((j*480+12,i*276+58),name,fill='white',font=font(17))
out.save(o/'transit-review.jpg',quality=91);out.thumbnail((840,1100));out.save(o/'transit-review-small.jpg',quality=87)
PY
