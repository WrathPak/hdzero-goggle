#!/bin/sh
# Host test for the phone download CGI (mkapp/app/www/cgi-bin/clips).
set -u
CGI="$(cd "$(dirname "$0")/../.." && pwd)/mkapp/app/www/cgi-bin/clips"
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
fail=0
check() { if ! eval "$1"; then echo "FAIL: $2"; fail=1; fi; }

mkdir -p "$T/dvr"
printf 'aaaa' > "$T/dvr/hdz_0001.mp4"
printf 'x' > "$T/dvr/hdz_0001.jpg"
printf 'bbbbbbbb' > "$T/dvr/hot_hdz_0002.ts"
printf '0:12\n' > "$T/dvr/hdz_0003.mp4.star.txt"
printf 'c' > "$T/dvr/hdz_0003.mp4"
printf 'z' > "$T/dvr/notes.txt"
printf 'z' > "$T/dvr/bad name.mp4"
printf '%s' "$T/dvr/hdz_0003.mp4" > "$T/now"
# clip lengths the goggles logged
printf 'hdz_0001.mp4,2\nhdz_0002.ts,1\nhdz_0003.mp4,1\nbroken line\n' > "$T/clips.csv"

run() { LUMEN_DVR_DIR="$T/dvr" LUMEN_NOW_RECORDING="$T/now" LUMEN_CLIP_LOG="$T/clips.csv" QUERY_STRING="$1" REQUEST_METHOD="$2" ${CGI_SH:-sh} "$CGI"; }

out=$(run "" GET)
body=$(printf '%s' "$out" | sed '1,/^\r*$/d')
check 'printf "%s" "$out" | head -n1 | grep -q "application/json"' "content type"
check 'printf "%s" "$body" | python3 -c "import json,sys; j=json.load(sys.stdin); assert len(j[\"clips\"])==3, j"' "three clips, valid JSON"
check 'printf "%s" "$body" | grep -q "\"n\":\"hdz_0001.mp4\",\"s\":4,\"t\":[0-9]*,\"star\":0,\"fav\":0,\"thumb\":1,\"d\":2}"' "clip fields and length"
check 'printf "%s" "$body" | grep -q "\"n\":\"hot_hdz_0002.ts\",\"s\":8,\"t\":[0-9]*,\"star\":0,\"fav\":1,\"thumb\":0,\"d\":1}"' "favourite keeps its length"

# newest first
touch -d '2026-01-01 10:00' "$T/dvr/hdz_0001.mp4"
touch -d '2026-01-01 11:00' "$T/dvr/hot_hdz_0002.ts"
touch -d '2026-01-01 12:00' "$T/dvr/hdz_0003.mp4"
order=$(run "" GET | sed '1,/^\r*$/d' | python3 -c 'import json,sys; print(" ".join(c["n"] for c in json.load(sys.stdin)["clips"]))')
check '[ "$order" = "hdz_0003.mp4 hot_hdz_0002.ts hdz_0001.mp4" ]' "newest first ($order)"

# crash clip cleanup: only logged clips under the limit that aren't starred,
# favourites or recording
cp "$T/dvr/hdz_0001.mp4" "$T/keep.mp4"
printf 'e' > "$T/dvr/hdz_0004.mp4"; printf 'j' > "$T/dvr/hdz_0004.jpg"; echo 'hdz_0004.mp4,3' >> "$T/clips.csv"
printf 'f' > "$T/dvr/hdz_0005.mp4"; echo 'hdz_0005.mp4,90' >> "$T/clips.csv"
printf 'g' > "$T/dvr/hdz_0006.mp4"   # length never logged
printf 's' > "$T/dvr/hdz_0007.mp4"; printf '0:01\n' > "$T/dvr/hdz_0007.mp4.star.txt"; echo 'hdz_0007.mp4,2' >> "$T/clips.csv"
check 'run "cleanup=5" GET | grep -q "bad request"' "cleanup needs POST"
check 'run "cleanup=0" POST | grep -q "bad request"' "cleanup range"
check 'run "cleanup=x" POST | grep -q "bad request"' "cleanup number"
res=$(run "cleanup=5" POST | sed '1,/^\r*$/d')
check 'printf "%s" "$res" | grep -q "\"ok\":true,\"deleted\":2,\"freed\":5"' "cleanup result ($res)"
check '[ ! -e "$T/dvr/hdz_0001.mp4" ] && [ ! -e "$T/dvr/hdz_0004.mp4" ] && [ ! -e "$T/dvr/hdz_0004.jpg" ]' "short clips gone"
check '[ -e "$T/dvr/hot_hdz_0002.ts" ] && [ -e "$T/dvr/hdz_0003.mp4" ] && [ -e "$T/dvr/hdz_0005.mp4" ] && [ -e "$T/dvr/hdz_0006.mp4" ] && [ -e "$T/dvr/hdz_0007.mp4" ]' "favourite, recording, long, unknown and starred kept"
cp "$T/keep.mp4" "$T/dvr/hdz_0001.mp4"; rm -f "$T/dvr/hdz_0005.mp4" "$T/dvr/hdz_0006.mp4" "$T/dvr/hdz_0007.mp4" "$T/dvr/hdz_0007.mp4.star.txt"
check 'printf "%s" "$body" | grep -q "\"n\":\"hdz_0003.mp4\",\"s\":1,\"t\":[0-9]*,\"star\":1"' "star"
check 'printf "%s" "$body" | grep -q "\"recording\":\"hdz_0003.mp4\""' "recording name"
check '! printf "%s" "$body" | grep -q "notes.txt\|bad name"' "non-clips hidden"

check 'run "del=hdz_0001.mp4" GET | grep -q "bad request"' "delete needs POST"
check 'run "del=../x.mp4" POST | grep -q "bad request"' "path refused"
check 'run "del=hdz_0001.jpg" POST | grep -q "bad request"' "only clips"
check 'run "del=hdz_0003.mp4" POST | grep -q "still recording"' "recording protected"
check 'run "del=hdz_0009.mp4" POST | grep -q "not found"' "missing"
check 'run "del=hdz_0001.mp4" POST | grep -q "\"ok\":true"' "delete ok"
check '[ ! -e "$T/dvr/hdz_0001.mp4" ] && [ ! -e "$T/dvr/hdz_0001.jpg" ]' "clip and thumbnail gone"
check '[ -e "$T/dvr/hdz_0003.mp4" ]' "others kept"

rm -rf "$T/dvr"
check 'run "" GET | sed "1,/^\r*$/d" | python3 -c "import json,sys; assert json.load(sys.stdin)[\"clips\"]==[]"' "no card"

if [ $fail = 0 ] && [ -z "${LUMEN_BB:-}" ] && command -v qemu-arm >/dev/null && [ -d "${ROOTFS:-/root/rootfs}" ]; then
    # Again with the goggles' own busybox (awk, stat, sort differ from GNU).
    BBX="qemu-arm -L ${ROOTFS:-/root/rootfs} $(cd "$(dirname "$0")/../.." && pwd)/mkapp/app/services/busybox/busybox"
    LUMEN_BB="$BBX" CGI_SH="$BBX sh" sh "$0" >/dev/null || { echo "FAIL: with the goggles' busybox"; fail=1; }
fi
[ $fail = 0 ] && echo "clips cgi: all tests passed${LUMEN_BB:+ (goggles' busybox)}"
exit $fail
