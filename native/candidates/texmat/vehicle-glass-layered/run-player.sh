#!/usr/bin/env bash
set -euo pipefail
A=/tmp/layered-vehicle-glass
W=$(mktemp -d /dev/shm/vehicle-player.XXXXXX);trap 'rm -rf "$W"' EXIT
TEEF_TEXMAT=1 TEEF_TEXMAT_BANK=/tmp/p0-boing06/base/vfs/rally-texmat.bin "$A/proof/player-probe" /tmp/powertrain-oem-2828/donor/mini.triz /tmp/powertrain-oem-2828/donor/mini-atlas.rgbz 0 "$W" >"$A/proof/player.log" 2>&1
python - "$W" "$A" <<'PY'
from PIL import Image,ImageDraw,ImageFont
import sys
from pathlib import Path
p=Path(sys.argv[1]);A=Path(sys.argv[2]);out=Image.new('RGB',(1280,418),'#182530');d=ImageDraw.Draw(out);f=lambda n:ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf',n);d.text((12,8),'Actual playable MINI mesh • same 960 physical ticks / pose / lighting',fill='white',font=f(23))
for j,mode in enumerate(['old','new']):
 im=Image.open(p/f'player-{mode}.ppm').resize((630,354));out.paste(im,(5+j*640,60));d.text((8+j*640,37),('Legacy opaque' if j==0 else 'Default layered optical pane'),font=f(17),fill='white')
out.save(A/'proof/player-review.jpg',quality=92)
PY
