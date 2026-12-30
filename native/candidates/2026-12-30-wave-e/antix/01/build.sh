#!/bin/sh
set -eu
BASE=${BASE:-/tmp/rugid-obstacle-v013}
V12=${V12:-/tmp/rugid-movement-v012-astra}
V10=${V10:-/tmp/rugid-movement-v010-astra}
M=${M:-/tmp/sol-merge-1515/merged}
B=${B:-/tmp/sol-merge-1515/base}
g++ -std=c++17 -pipe -O2 -I"$BASE/patched" -I"$V12/patched" -I"$BASE" -I"$V10/patched" -I"$V10" -I"$M" -I"$B" antix-course.cpp -lz -o antix-course
