#!/bin/sh
set -eu
cd "$(dirname "$0")"
python3 prepare.py
g++ -std=c++17 -O2 -pipe -I. -I/tmp/rugid-reaction -I/tmp/rugid-obstacle-v013/patched -I/tmp/rugid-movement-v012-astra/patched -I/tmp/rugid-obstacle-v013 -I/tmp/rugid-movement-v012-astra -I/tmp/rugid-movement-v010-astra/patched -I/tmp/rugid-movement-v010-astra -I/tmp/sol-merge-1515/merged -I/tmp/sol-merge-1515/base line.cpp -lz -o line
