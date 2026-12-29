#!/bin/bash
set -euo pipefail
D="$(cd "$(dirname "$0")" && pwd)"
S="${1:?Supply actual TEEF source directory containing park.hpp}"
O="${2:?Supply a new output directory}"
test ! -e "$O"; mkdir "$O"
(cd "$S"; sha256sum -c "$D/teef-header-pin.sha256")
for mode in native ubsan asan; do
 flags=(-O2)
 if [[ "$mode" = ubsan ]]; then flags=(-O1 -g -fsanitize=undefined -fno-sanitize-recover=all); fi
 if [[ "$mode" = asan ]]; then flags=(-O1 -g -fsanitize=address -fno-omit-frame-pointer -no-pie); fi
 for f in native-test donor-test;do
   g++ -std=c++17 "${flags[@]}" -Wall -Wextra -Wno-missing-field-initializers -I"$S" "$D/$f.cpp" -o "$O/$mode-$f"
   ASAN_OPTIONS=detect_leaks=0 "$O/$mode-$f" >"$O/$mode-$f.log" 2>"$O/$mode-$f.stderr"
   cmp "$D/$f.expected.log" "$O/$mode-$f.log"
 done
done
echo 'PASS native, UBSan, ASan exact deterministic proof'
