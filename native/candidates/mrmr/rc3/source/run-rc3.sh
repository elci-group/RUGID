#!/bin/sh
set -eu
cd "$(dirname "$0")"
unset MRMR_DURABLE_COMPACT MRMR_FAULT_FLOOR MRMR_FAULT_EVENT
CXX="${CXX:-g++}"
FLAGS="-std=c++17 -O2 -Wall -Wextra -Werror"
./run-combined.sh > legacy-regression.log 2>&1
"$CXX" $FLAGS -DMRMR_COMPACTION_FIXTURE server.cpp -o server-long
"$CXX" $FLAGS ../legacy-codec/codec-d02-proof.cpp -o codec-d02-old
"$CXX" $FLAGS codec-d02-proof.cpp -o codec-d02-proof
./codec-d02-old > codec-d02-legacy.bin
./codec-d02-proof > codec-d02-current.bin
cmp codec-d02-legacy.bin codec-d02-current.bin
sha256sum codec-d02-legacy.bin codec-d02-current.bin > codec-d02-proof.sha256
"$CXX" $FLAGS -fsanitize=undefined -fno-sanitize-recover=all codec-d03-test.cpp -o codec-d03-test
./codec-d03-test > codec-d03-test.log
python3 test_compaction.py >compaction-final.log
printf '%s\n' 'PASS RC3: original RC2 full regression, D02 codec exact, D03 UBSan codec and six actual TCP compaction cases.'
