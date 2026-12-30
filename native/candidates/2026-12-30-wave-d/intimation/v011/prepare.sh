#!/bin/sh
set -eu
: "${PREV:?absolute expanded 0.10 native candidate}"
mkdir -p patched
for n in human-pose.hpp human-render.hpp; do cp -- "$PREV/patched/$n" "patched/$n"; done
sha256sum -c renderer-inputs.sha256
patch --fuzz=0 -p1 <renderer-v010-v011.patch
sha256sum -c renderer-outputs.sha256
