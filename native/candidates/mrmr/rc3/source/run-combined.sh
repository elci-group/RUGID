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
"$CXX" $FLAGS budget-test.cpp -o budget-test
./budget-test > combined-budget.log
"$CXX" $FLAGS server.cpp -o server
"$CXX" $FLAGS -DMRMR_FAULT_INJECTION server.cpp -o server-fault
unset MRMR_SERVER MRMR_STORE MRMR_ADAPTIVE_GLOBAL MRMR_ADAPTIVE_EXTRA MRMR_DURABLE_EVENT_CAP MRMR_DURABLE_MAX_BYTES
python3 test_session.py > legacy-session.log
cp server-metrics.json legacy-session-server.json
cp client-metrics.json legacy-session-client.json
python3 test_overflow.py > legacy-overflow.log
cp overflow-client-metrics.json legacy-overflow-client.json
# Fresh directory: never overwrite an existing canonical checkpoint from prior run.
D=$(mktemp -d "$PWD/session-proof.XXXXXX")
MRMR_STORE="$D/normal.bin" MRMR_ADAPTIVE_GLOBAL=13 python3 test_session.py > combined-session.log
cp server-metrics.json combined-session-server.json
cp client-metrics.json combined-session-client.json
MRMR_ADAPTIVE_GLOBAL=13 python3 test_durable.py > combined-durable.log
printf '%s\n' 'PASS combined MRMR normal, legacy, replay, crash, lock and capacity cases.'
