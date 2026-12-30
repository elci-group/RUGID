#!/bin/sh
set -eu
cd "$(dirname "$0")"
export TEEF_HUMAN_BANK=${TEEF_HUMAN_BANK:-/tmp/sol-merge-1515/source-assets/humans}
export TEEF_TEXMAT=1 TEEF_TEXMAT_BANK=${TEEF_TEXMAT_BANK:-/tmp/sol-merge-1515/source-assets/native-bank.bin}
run(){ d=$1; shift; mkdir -p "$d"; (cd "$d"; ../contact "$@" >result.txt 2>errors.txt); }
case "${1:-all}" in
 a) for c in 2 3 4; do run "r$c" "$c" 0 1; done ;;
 b) for c in 0 1 5 6; do run "r$c" "$c" 0 0; done ;;
 re) run repeat 2 1 0; run legacy --legacy-08 0 0 0;;
 all) sh "$0" a; sh "$0" b; sh "$0" re;;
esac
