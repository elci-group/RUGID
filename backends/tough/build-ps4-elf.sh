#!/bin/sh
# Authorized SDK compile/link only. This script never creates a package,
# signs code, installs code, or changes the console or its security settings.
set -eu
src=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd)
: "${OPENORBIS_ROOT:?Set to the configured OpenOrbis v0.5.4 SDK root}"
: "${CLANGXX:?Set to the configured Clang 18 C++ compiler}"
: "${LD_LLD:?Set to the configured LLVM 18 linker}"
rustc=${RUSTC:-rustc}
out=${1:?Supply a fresh output directory}
if [ -e "$out" ]; then echo "Choose a fresh output directory." >&2; exit 2; fi
mkdir "$out"
out=$(CDPATH='' cd -- "$out" && pwd)
oo=$(CDPATH='' cd -- "$OPENORBIS_ROOT" && pwd)
"$rustc" --version
"$CLANGXX" --version
"$LD_LLD" --version
"$rustc" --edition=2021 --crate-type lib -C panic=abort -C relocation-model=pic -C no-redzone=yes -O \
    --emit=obj "$src/core/src/lib.rs" -o "$out/core.o"
"$CLANGXX" --target=x86_64-pc-freebsd12-elf -std=gnu++17 -isysroot "$oo" \
    -isystem "$oo/include" -isystem "$oo/include/c++/v1" -fPIC -funwind-tables \
    -Wall -Wextra -O2 -DNDEBUG -DPOLLO_PS4=1 "-ffile-prefix-map=$src=/rugid/tough" \
    "-ffile-prefix-map=$oo=/openorbis" -c "$src/probe/game.cpp" -o "$out/game.o"
"$LD_LLD" "$out/game.o" "$out/core.o" -o "$out/tough-probe.elf" -m elf_x86_64 -pie \
    --script "$oo/link.x" --eh-frame-hdr "-L$oo/lib" -lc -lkernel -lc++ -lSceSysmodule -lpthread "$oo/lib/crt1.o"
printf '%s\n' "Unsigned PS4 development ELF built. Package and console launch NOT tested."
