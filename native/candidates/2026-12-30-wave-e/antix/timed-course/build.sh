#!/bin/sh
set -eu
cd "$(dirname "$0")"
A=/tmp/rugid-antix-arcade/base
B=/tmp/rugid-obstacle-v013
V12=/tmp/rugid-movement-v012-astra
V10=/tmp/rugid-movement-v010-astra
M=/tmp/sol-merge-1515
g++ -pipe -std=c++17 -O2 -I"$A/patched" -I"$A" -I"$B/patched" -I"$V12/patched" -I"$B" -I"$V10/patched" -I"$V10" -I"$M/merged" -I"$M/base" course.cpp -lz -o course
