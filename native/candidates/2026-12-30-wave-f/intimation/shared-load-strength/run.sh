#!/bin/sh
set -eu
cd "$(dirname "$0")"
export TEEF_HUMAN_BANK=${TEEF_HUMAN_BANK:-/tmp/sol-merge-1515/source-assets/humans}
export TEEF_TEXMAT=1 TEEF_TEXMAT_BANK=${TEEF_TEXMAT_BANK:-/tmp/sol-merge-1515/source-assets/native-bank.bin}
run(){ mkdir -p "$1"; d="$1"; shift; (cd "$d"; ../tug "$@" >run.log 2>err.log); }
case "${1:-all}" in
 a) run q0 0;run q1 1;run q2 2;;
 b) run q3 3;run q4 4;run repeat 0;;
 media) run media0 0 video;;
 all) sh "$0" a;sh "$0" b;;
esac
