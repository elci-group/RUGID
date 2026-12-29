#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
S=/tmp/teef-graham-corner-high-1247/native
R=/tmp/teef-rider-fix/candidate
mkdir -p headers
for f in "$S"/headers/*; do target=headers/"$(basename "$f")"; [[ -e "$target" ]] || ln -s "$f" "$target"; done
for f in assets junction.tri experimental-texmat.bin graffiti-rgb.bin; do [[ -e "$f" ]] || ln -s "$S/$f" "$f"; done
[[ -e bike-only.dat ]] || ln -s "$R/assets/bike-only.dat" bike-only.dat
[[ -e rugid.o ]] || ln -s "$R/rugid.o" rugid.o
sha256sum -c dependencies.sha256
sha256sum -c native-source-pins-final.sha256
g++ -std=gnu++17 -O1 -pthread -ffunction-sections -fdata-sections -Wl,--gc-sections -I headers demo.cpp rugid.o -lz -o demo-final
export TEEF_TEXMAT=1 TEEF_TEXMAT_BANK="$PWD/experimental-texmat.bin" TEEF_HUMAN_BANK="$R/assets"
./demo-final 0 2>rerun-video.log | ffmpeg -v error -y -f rawvideo -pix_fmt rgb24 -s 960x540 -framerate 15 -i - -c:v libx264 -threads 2 -preset veryfast -crf 22 -maxrate 1M -bufsize 2M -pix_fmt yuv420p -movflags +faststart rerun.mp4
mv metrics.csv rerun-video-metrics.csv
./demo-final 3 2>rerun-ab.log | ffmpeg -v error -y -f rawvideo -pix_fmt rgb24 -s 960x540 -framerate 15 -i - -frames:v 4 -threads 1 rerun-ab-%d.png
mv metrics.csv rerun-ab-metrics.csv
