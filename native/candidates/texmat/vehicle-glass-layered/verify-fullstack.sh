#!/usr/bin/env bash
set -euo pipefail
A=/tmp/layered-vehicle-glass;P=/tmp/teef-fullstack-1601;H="$P/release/source/headers"
W=$(mktemp -d /dev/shm/glass-fullstack.XXXXXX);trap 'rm -rf "$W"' EXIT
mkdir -p "$W/erfa";tar xzf "$P/release/erfa-v2.0.1.tar.gz" -C "$W/erfa";E="$W/erfa/erfa-2.0.1"
(cd "$E";mkdir -p obj;find src -maxdepth 1 -name '*.c' ! -name 't_erfa*' ! -name 'erfaversion.c' -print0 | xargs -0 -P4 -I{} sh -c 'gcc -std=c99 -O2 -Isrc -c "$1" -o "obj/$(basename "${1%.c}").o"' _ {};ar rcs obj/liberfa.a obj/*.o)
g++ -std=c++17 -O2 -pthread -ffunction-sections -fdata-sections -Wl,--gc-sections -I"$A/src" -I"$P" -I"$H" -I"$E/src" -DASTRAL_USE_ERFA "$A/src/runtime.cpp" -lz "$E/obj/liberfa.a" -lm -o "$W/runtime" > "$A/proof/fullstack-build.log" 2>&1
cd "$W";for f in "$P"/{scene.tri,stars.csv,ephemeris.bin,mini.triz,mini-atlas.rgbz,LED-master-5490x2160.png,adapters,assets};do ln -sf "$f" .;done
export TEEF_TEXMAT=1 TEEF_TEXMAT_BANK="$P/fullstack-bank.bin"
TEEF_VEHICLE_GLASS=0 ./runtime "$P" > "$A/proof/fullstack-legacy.log" 2>&1
cmp TEEF-Piccadilly-Full-Stack.ppm "$P/front/TEEF-Piccadilly-Full-Stack.ppm"
sha256sum TEEF-Piccadilly-Full-Stack.ppm "$P/front/TEEF-Piccadilly-Full-Stack.ppm" > "$A/proof/fullstack-optout.sha256"
mv TEEF-Piccadilly-Full-Stack.ppm legacy.ppm
./runtime "$P" > "$A/proof/fullstack-enabled.log" 2>&1
sha256sum TEEF-Piccadilly-Full-Stack.ppm > "$A/proof/fullstack-enabled.sha256"
python - "$A" <<'PY'
from PIL import Image,ImageDraw,ImageFont
import numpy as np,sys
from pathlib import Path
A=Path(sys.argv[1]);a=Image.open('legacy.ppm');b=Image.open('TEEF-Piccadilly-Full-Stack.ppm');aa=np.array(a);bb=np.array(b);d=np.any(aa!=bb,axis=2);n=int(np.sum(d));assert n>0
out=Image.new('RGB',(1280,450),'#14222e');dr=ImageDraw.Draw(out);f=lambda n:ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf',n);dr.text((12,7),'Piccadilly actual full-stack host • same source scene, vehicle glazing policy only',fill='white',font=f(20));dr.text((12,34),f'Legacy opaque opt-out byte-exact; final distinct pixels {n:,}',fill='#cee0eb',font=f(16))
for i,(im,lab) in enumerate(((a,'Opt-out legacy original'),(b,'Default layered glazing'))):out.paste(im.resize((630,354)),(5+i*640,74));dr.text((8+i*640,53),lab,fill='white',font=f(16))
out.save(A/'proof/fullstack-review.jpg',quality=91)
(A/'proof/fullstack-delta.txt').write_text(f'Post-effects fullstack final pixels changed: {n}\n')
PY
