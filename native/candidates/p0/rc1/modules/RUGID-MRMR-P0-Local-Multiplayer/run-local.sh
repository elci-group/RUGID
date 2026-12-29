#!/bin/sh
set -eu
cd "$(dirname "$0")"
CXX="${CXX:-g++}"
FLAGS="-std=c++17 -O2 -Wall -Wextra -Werror"
mkdir -p regression
for f in test loopback pressure; do
 "$CXX" $FLAGS "$f.cpp" -o "regression/$f"
 "regression/$f" > "regression/original-$f.log"
done
"$CXX" $FLAGS server.cpp -o server
python3 test_session.py > session.log
python3 test_overflow.py > overflow.log
printf 'PASS original core and live TCP qualifications.\n'
