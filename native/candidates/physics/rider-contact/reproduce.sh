#!/bin/bash
set -euo pipefail
pack=$(cd "$(dirname "$0")";pwd)
original=$(realpath "$1"); assets=$(realpath "$2"); out=$(realpath -m "$3")
test ! -e "$out";mkdir -p "$out"/{source,old,new}
cp -a "$original"/*.hpp "$original"/*.cpp "$original"/rugid.o "$out/source/"
(cd "$out/source";patch --batch --fuzz=0 -p1 < "$pack/diagnostics/combined.patch")
ln -s "$assets" "$out/old/assets";ln -s "$assets" "$out/new/assets"
g++ -std=c++17 -O2 -pthread "$original/play.cpp" "$original/rugid.o" -ldl -lz -o "$out/old/play"
g++ -std=c++17 -O2 -pthread "$out/source/play.cpp" "$out/source/rugid.o" -ldl -lz -o "$out/new/play"
(cd "$out/old";./play 9000 test >title.out 2>title.log)
(cd "$out/new";./play 9000 test >title.out 2>title.log)
cmp "$out/old/telemetry.csv" "$out/new/telemetry.csv"
cp "$pack/riding-qualification.cpp" "$pack/review.cpp" "$out/source/"
g++ -std=c++17 -O2 -pthread "$out/source/riding-qualification.cpp" "$out/source/rugid.o" -ldl -lz -o "$out/new/riding-qualification"
(cd "$out/new";./riding-qualification)
g++ -std=gnu++17 -O2 -ffast-math -pthread "$out/source/review.cpp" "$out/source/rugid.o" -ldl -lz -o "$out/new/review"
(cd "$out/new";./review still 2)
