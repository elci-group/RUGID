#!/bin/bash
set -eu
root=$PWD
id=IV0000-RGDT00001_00-RUGIDTOUGH000001
mkdir "$1"
bash review/experiments/teef-qualification/build-device.sh "$1/build"
cd "$1"
mkdir -p pkgroot/{assets/misc,sce_module,sce_sys/about} candidate
create-fself -in=build/tough-device.elf -out=build/app.oelf --eboot pkgroot/eboot.bin --paid 0x3800000000000011
readoelf -a build/app.oelf > elf.txt
cd pkgroot
cp "$root/junction.indexed" assets/misc/
cp "$OPENORBIS_ROOT"/src/modules/{libSceFios2,libc}.prx sce_module/
cp "$OPENORBIS_ROOT"/src/modules/right.sprx sce_sys/about/
cp "$root/icon0.png" sce_sys/
PkgTool.Core sfo_new sce_sys/param.sfo
field(){ PkgTool.Core sfo_setentry sce_sys/param.sfo "$1" --type "$2" --maxsize "$3" --value "$4"; }
field APP_TYPE Integer 4 1
field APP_VER Utf8 8 01.00
field ATTRIBUTE Integer 4 0
field CATEGORY Utf8 4 gd
field CONTENT_ID Utf8 48 "$id"
field DOWNLOAD_DATA_SIZE Integer 4 0
field SYSTEM_VER Integer 4 0
field TITLE Utf8 128 "RUGID Tough - GPU Test"
field TITLE_ID Utf8 12 RGDT00001
field VERSION Utf8 8 01.00
create-gp4 -out pkg.gp4 --content-id="$id" --files 'assets/misc/junction.indexed eboot.bin sce_module/libSceFios2.prx sce_module/libc.prx sce_sys/about/right.sprx sce_sys/icon0.png sce_sys/param.sfo'
cd ..
PkgTool.Core pkg_build pkgroot/pkg.gp4 candidate
PkgTool.Core pkg_validate --verbose "candidate/$id.pkg" >validate.log
PkgTool.Core pkg_extract --passcode 00000000000000000000000000000000 "candidate/$id.pkg" extracted
find extracted -type f |head -25
