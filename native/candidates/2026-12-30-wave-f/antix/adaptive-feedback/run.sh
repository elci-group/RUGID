#!/bin/sh
set -eu
cd "$(dirname "$0")"
export TEEF_HUMAN_BANK=${TEEF_HUMAN_BANK:-/tmp/sol-merge-1515/source-assets/humans}
export TEEF_TEXMAT=1 TEEF_TEXMAT_BANK=${TEEF_TEXMAT_BANK:-/tmp/sol-merge-1515/source-assets/native-bank.bin}
run(){ mkdir -p "$1";d="$1";shift;(cd "$d";../feedback "$@" >run.log 2>err.log);}
case "${1:-all}" in
 trials) run final128 128;;
 repeat) run finalrepeat 128;;
 media) run finaldemo 0 video;;
 all) sh "$0" trials;sh "$0" repeat;sh "$0" media;;
esac
