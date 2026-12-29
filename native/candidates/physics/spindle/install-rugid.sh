#!/usr/bin/env bash
set -euo pipefail
here=$(cd "$(dirname "$0")";pwd)
target="${1:?pass the path to the RUGID checkout}"
modules="$target/src/physics/mod.rs"
test -f "$modules"
test -f "$target/Cargo.toml"
for path in src/physics/spindle.rs src/physics/spindle/fixture.rs src/bin/spindle_flag.rs; do
  if [ -e "$target/$path" ] && ! cmp -s "$here/$path" "$target/$path"; then
    echo "Would overwrite an existing different file: $target/$path" >&2
    exit 1
  fi
done
python3 - "$modules" <<'PY'
from pathlib import Path
import sys
p=Path(sys.argv[1])
s=p.read_text()
if 'pub mod spindle;' not in s:
    needle='pub mod spacetime;'
    if s.count(needle)!=1:
        raise SystemExit('Cannot locate RUGID physics module registration.')
    p.write_text(s.replace(needle,needle+'\npub mod spindle;'))
PY
install -Dm644 "$here/src/physics/spindle.rs" "$target/src/physics/spindle.rs"
install -Dm644 "$here/src/physics/spindle/fixture.rs" "$target/src/physics/spindle/fixture.rs"
install -Dm644 "$here/src/bin/spindle_flag.rs" "$target/src/bin/spindle_flag.rs"
