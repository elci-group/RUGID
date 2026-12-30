#!/bin/sh
set -eu
cd "$(dirname "$0")"
export TEEF_HUMAN_BANK=${TEEF_HUMAN_BANK:-/tmp/sol-merge-1515/source-assets/humans}
export TEEF_TEXMAT=1 TEEF_TEXMAT_BANK=${TEEF_TEXMAT_BANK:-/tmp/sol-merge-1515/source-assets/native-bank.bin}
run(){ d=$1; shift; mkdir -p "$d"; (cd "$d"; ../contest "$@" >run.log 2>errors.log); }
case "${1:-all}" in
 media) run media3 3 video;;
 a) for i in 0 1 2; do run "q$i" "$i"; done;;
 b) for i in 3 4 5 6; do run "q$i" "$i"; done;;
 all) sh "$0" a;sh "$0" b;;
esac
