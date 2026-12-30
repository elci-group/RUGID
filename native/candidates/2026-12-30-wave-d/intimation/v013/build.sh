#!/bin/sh
set -eu
g++ -std=c++17 -pipe -O2 -Ipatched -I/tmp/rugid-movement-v012-astra/patched -I. -I/tmp/rugid-movement-v010-astra/patched -I/tmp/rugid-movement-v010-astra -I/tmp/sol-merge-1515/merged -I/tmp/sol-merge-1515/base course.cpp -lz -o course
