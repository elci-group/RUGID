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
sed 's/^int main(int ac,char\*\*av){/int legacy08(int ac,char**av){/; $s/^}/return 0;}/' upstream08/broker-retina.cpp > broker-retina-entry.hpp
g++ -std=c++17 -pipe -O2 -pthread -I"$A" -I"$A/base" -I"$B/patched" -I"$V12/patched" -I"$B" -I"$V10/patched" -I"$V10" -I"$M/merged" -I"$M/base" -I"$R" -Iupstream08 contact.cpp -lz -o contact
