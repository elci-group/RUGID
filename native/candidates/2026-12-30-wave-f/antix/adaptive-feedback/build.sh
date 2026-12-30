#!/bin/sh
set -eu
cd "$(dirname "$0")"
ROOT=${RUGID_NATIVE_ROOT:-/tmp}
A="$ROOT"/rugid-antix-contingency
R="$ROOT"/rugid-retina-literacy-astra
B="$ROOT"/rugid-obstacle-v013
V12="$ROOT"/rugid-movement-v012-astra
V10="$ROOT"/rugid-movement-v010-astra
M="$ROOT"/sol-merge-1515
P="$ROOT"/rugid-antix-09-contact
g++ -std=c++17 -pipe -O2 -pthread -I"$A" -I"$A/base" -I"$B/patched" -I"$V12/patched" -I"$B" -I"$V10/patched" -I"$V10" -I"$M/merged" -I"$M/base" -I"$R" -I. -Iupstream08 feedback.cpp -lz -o feedback
