#!/bin/bash
# Render every demo to output/demos/. Stops at the first failure.
set -euo pipefail
cd "$(dirname "$0")/.."

# Some demos are designed for a particular window shape.
size_of() {
    case "$1" in
        08_multi_rotation) echo 1200x400 ;;
        16_calculator) echo 400x600 ;;
        17_media_player) echo 1200x800 ;;
        *) echo 800x600 ;;
    esac
}

cargo build --quiet --no-default-features --bin rdf_render
mkdir -p output/demos

count=0
for scene in demos/rdf/*.gscene; do
    name=$(basename "$scene" .gscene)
    # Frame 20 shows the 3D shapes turned, rather than face on.
    cargo run --quiet --no-default-features --bin rdf_render -- "$scene" \
        --size "$(size_of "$name")" --frames 20 --output "output/demos/$name.svg"
    count=$((count + 1))
done
echo "Rendered $count demos to output/demos/"
