#!/bin/bash
set -euo pipefail
ffmpeg -v error -y -i risk-0-8-396.mp4 -i risk-1-8-396.mp4 -i risk-2-8-396.mp4 -filter_complex_threads 1 -filter_complex "[0:v]subtitles=risk-0-8-396.ass[a];[1:v]subtitles=risk-1-8-396.ass[b];[2:v]subtitles=risk-2-8-396.ass[c];[a][b][c]concat=n=3:v=1:a=0[v]" -map '[v]' -an -c:v libx264 -pix_fmt yuv420p -preset fast -crf 25 -threads 2 -movflags +faststart RUGID-Risk-Intimation-Comparison.mp4
