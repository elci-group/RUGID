#!/bin/sh
# Compile/link candidate only, with the same authorized OpenOrbis interface
# as Tough. No installation, package signing or security changes.
set -eu
src=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd)
: "${OPENORBIS_ROOT:?Authorized OpenOrbis v0.5.4 SDK required}"
: "${CLANGXX:?Pinned LLVM18 clang++ required}"
: "${LD_LLD:?Pinned LLVM18 linker required}"
out=${1:?Specify fresh output directory}
mkdir "$out";out=$(CDPATH='' cd -- "$out" && pwd)
oo=$(CDPATH='' cd -- "$OPENORBIS_ROOT" && pwd)
"$CLANGXX" --target=x86_64-pc-freebsd12-elf -std=gnu++17 -isysroot "$oo" \
  -isystem "$oo/include" -isystem "$oo/include/c++/v1" -I"$src/../../backends/tough/probe" \
  -O2 -fPIC -funwind-tables -DPOLLO_PS4=1 -Wall -Wextra -c "$src/console/device.cpp" -o "$out/game.o"
"$LD_LLD" "$out/game.o" -o "$out/tough-device.elf" -m elf_x86_64 -pie \
  --script "$oo/link.x" --eh-frame-hdr "-L$oo/lib" -lc -lkernel -lc++ -lSceSysmodule -lpthread "$oo/lib/crt1.o"
echo "Unsigned development ELF; requires packaging and physical console qualification."
