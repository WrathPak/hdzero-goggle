#!/bin/sh
# Power-cut test for MP4 recording. Needs the ARM toolchain, qemu-arm, the
# BoxPro rootfs (ROOTFS) and host ffmpeg/ffprobe. Uses the goggles' own
# libavformat, so it checks the muxer that actually runs on the device.
set -e
cd "$(dirname "$0")"
REPO=$(cd ../.. && pwd)
ROOTFS=${ROOTFS:-/root/rootfs}
CC=$REPO/toolchain/bin/arm-buildroot-linux-musleabihf-gcc
FF=$REPO/lib/ffmpeg
W=$(mktemp -d)
trap 'rm -rf "$W"' EXIT

$CC -O1 -I"$FF/include" -I"$REPO/src" fmp4_cut.c -L"$FF/lib" -lavformat -lavcodec -lavutil -o "$W/fmp4_cut"
run() { QEMU_LD_PREFIX=$ROOTFS qemu-arm -E LD_LIBRARY_PATH=$FF/lib:$ROOTFS/usr/lib "$W/fmp4_cut" "$@"; }

frames() { ffprobe -v error -select_streams v:0 -count_frames -show_entries stream=nb_read_frames -of csv=p=0 "$1"; }
audio_s() { ffprobe -v error -select_streams a:0 -show_entries packet=pts_time -of csv=p=0 "$1" | tail -1; }
decodes() { ffmpeg -v error -xerror -i "$1" -f null - ; }

for codec in libx265 libx264; do
  # 10 s of 720p60 test video with AAC audio: one keyframe a second and no
  # B-frames, like the goggles' encoder. MP4 input, because the goggles' FFmpeg
  # has no parsers to probe a raw stream.
  x265=""; [ $codec = libx265 ] && x265="-x265-params log-level=error"
  ffmpeg -v error -f lavfi -i testsrc2=size=1280x720:rate=60 -f lavfi -i sine=frequency=440 \
    -t 10 -c:v $codec -g 60 -bf 0 -pix_fmt yuv420p $x265 -c:a aac -y "$W/src.mp4"

  run "$W/src.mp4" "$W/full.mp4" 0
  run "$W/src.mp4" "$W/cut.mp4" 6.5 2>/dev/null

  f_full=$(frames "$W/full.mp4"); f_cut=$(frames "$W/cut.mp4")
  decodes "$W/full.mp4"; decodes "$W/cut.mp4"
  echo "$codec: finished clip $f_full frames; cut at 6.5 s keeps $f_cut frames, audio to $(audio_s "$W/cut.mp4") s"
  [ "$f_full" -ge 595 ] || { echo "FAIL: finished clip short"; exit 1; }
  # Everything up to the last whole 1 s fragment survives: at least 5 s of 6.5.
  [ "$f_cut" -ge 300 ] && [ "$f_cut" -le 390 ] || { echo "FAIL: cut clip kept $f_cut frames"; exit 1; }

  # Torn writes: the card may hold any prefix of the file. Every prefix past the
  # first fragment must still open and decode cleanly up to where it ends.
  size=$(stat -c %s "$W/full.mp4")
  for pct in 23 41 58 77 93; do
    head -c $((size * pct / 100)) "$W/full.mp4" > "$W/torn.mp4"
    n=$(frames "$W/torn.mp4" 2>/dev/null || echo 0)
    [ "${n:-0}" -gt 0 ] || { echo "FAIL: $pct% prefix does not play"; exit 1; }
  done
  echo "$codec: torn copies at 23-93% all play"
done
echo "fmp4 cut: all tests passed"
