#!/usr/bin/env bash
set -euo pipefail
: "${PREV:?}" "${RUGID_MERGED:?}" "${RUGID_BASE:?}" "${TEEF_HUMAN_BANK:?}" "${TEEF_TEXMAT_BANK:?}"
${CXX:-g++} -std=c++17 -pipe -O2 -I"$PREV/patched" -I"$PREV" -I"$RUGID_MERGED" -I"$RUGID_BASE" optout.cpp -lz -o optout-old
sh build.sh optout
export TEEF_TEXMAT=1
./optout-old | sha256sum >check-optout-010.sha256
./optout | sha256sum >check-optout-011.sha256
cmp check-optout-010.sha256 check-optout-011.sha256
cmp evidence/optout-010.sha256 check-optout-011.sha256
