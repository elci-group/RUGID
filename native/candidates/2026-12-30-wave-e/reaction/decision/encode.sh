#!/bin/sh
set -eu
cd "$(dirname "$0")"
for i in 0 1 3; do python3 hud.py "$i"; done
for i in 0 1; do
 ffmpeg -v error -y -i "c$i/native.mp4" -vf "tpad=stop_mode=clone:stop_duration=2.5,subtitles=labels-$i.ass" -an -c:v libx264 -preset fast -crf 27 -threads 2 -pix_fmt yuv420p "clip-$i.mp4" &
done
ffmpeg -v error -y -i c3/native.mp4 -vf "tpad=stop_mode=clone:stop_duration=9,drawbox=x=0:y=0:w=iw:h=ih:c=0x18282d@0.96:t=fill:enable='gte(t,13.2083)',subtitles=labels-3.ass" -an -c:v libx264 -preset fast -crf 27 -threads 2 -pix_fmt yuv420p clip-3.mp4 &
wait
printf "file 'clip-0.mp4'\nfile 'clip-1.mp4'\nfile 'clip-3.mp4'\n" >concat.txt
ffmpeg -v error -y -f concat -safe 0 -i concat.txt -c copy -movflags +faststart RUGID-Fight-or-Flight.mp4
ffprobe -v error -show_entries format=duration,size:stream=codec_name,width,height,avg_frame_rate,nb_frames -of json RUGID-Fight-or-Flight.mp4 >media.json
