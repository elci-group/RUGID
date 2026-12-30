#!/bin/sh
set -eu
cd "$(dirname "$0")"
A=/tmp/rugid-antix-contingency
R=/tmp/rugid-retina-literacy-astra
B=/tmp/rugid-obstacle-v013
V12=/tmp/rugid-movement-v012-astra
V10=/tmp/rugid-movement-v010-astra
M=/tmp/sol-merge-1515
g++ -std=c++17 -pipe -O2 -pthread -I"$A" -I"$A/base" -I"$B/patched" -I"$V12/patched" -I"$B" -I"$V10/patched" -I"$V10" -I"$M/merged" -I"$M/base" -I"$R" broker-retina.cpp -lz -o broker-retina
