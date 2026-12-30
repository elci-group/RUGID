#!/bin/sh
set -eu
g++ -std=c++17 -pipe -O2 -I/tmp/rugid-obstacle-v013/patched -I/tmp/rugid-movement-v012-astra/patched -I/tmp/rugid-obstacle-v013 -I/tmp/rugid-movement-v012-astra -I/tmp/rugid-movement-v010-astra/patched -I/tmp/rugid-movement-v010-astra -I/tmp/sol-merge-1515/merged -I/tmp/sol-merge-1515/base mixed.cpp -lz -o mixed
