#!/bin/bash
set -o pipefail
cd /tmp/hgp-capture
node bridge.mjs 2>node.log | OUTPUT=/tmp/hgp-capture/HGP-Full-Race-1080p.mp4 python render.py 2>render.log
s=$?
echo "$s" > capture-exit.txt
exit "$s"
