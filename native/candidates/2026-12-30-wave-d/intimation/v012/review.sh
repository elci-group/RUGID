#!/bin/bash
set -euo pipefail
old=${1:-/tmp/rugid-movement-v011-astra/RUGID-Work-Motion-0.11.mp4}
new=${2:-RUGID-Work-Motion-0.12.mp4}
# Same simulation tick in both native renders. Crops are 1:1, not regenerated or retimed poses.
# First the reach in real time, then its troublesome interval repeated at 1/4 speed.
ffmpeg -v error -y -i "$old" -i "$new" -filter_complex_threads 1 -filter_complex "
[0:v]crop=640:550:330:50[a];[1:v]crop=640:550:330:50[b];
[a][b]hstack,split=3[full][slow][second];
[full]trim=start=0:end=2.25,setpts=PTS-STARTPTS[f];
[slow]trim=start=0.958333:end=1.79167,setpts=4*(PTS-STARTPTS),fps=24[s];
[second]trim=start=8:end=15,setpts=PTS-STARTPTS[c];
[f][s][c]concat=n=3:v=1:a=0,pad=1280:720:0:85:color=0x101a22,
drawbox=x=639:y=85:w=2:h=550:color=0x7999a2:t=fill,
drawtext=text='BEFORE  /  0.11':fontsize=29:x=24:y=24:fontcolor=0xf4b18d,
drawtext=text='AFTER  /  0.12':fontsize=29:x=664:y=24:fontcolor=0xa1eace,
drawtext=text='Matched RUGID source frames   /   reach at normal speed':fontsize=23:x=24:y=661:fontcolor=white:enable='lt(t,2.25)',
drawtext=text='Same reach at quarter speed   /   watch the near elbow and wrist':fontsize=23:x=24:y=661:fontcolor=white:enable='between(t,2.25,5.55)',
drawtext=text='Second character   /   uncut reach and transfer at normal speed':fontsize=23:x=24:y=661:fontcolor=white:enable='gte(t,5.56)'
[v]" -map '[v]' -an -pix_fmt yuv420p -threads 2 -preset fast -crf 20 -c:v libx264 -movflags +faststart RUGID-Joint-Coherence-Before-After.mp4
ffmpeg -v error -y -ss 3.720 -i RUGID-Joint-Coherence-Before-After.mp4 -frames:v 1 -threads 1 RUGID-Joint-Coherence-Comparison.png
