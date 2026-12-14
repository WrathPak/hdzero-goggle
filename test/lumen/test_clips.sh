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

run() { LUMEN_DVR_DIR="$T/dvr" LUMEN_NOW_RECORDING="$T/now" QUERY_STRING="$1" REQUEST_METHOD="$2" sh "$CGI"; }

out=$(run "" GET)
body=$(printf '%s' "$out" | sed '1,/^\r*$/d')
check 'printf "%s" "$out" | head -n1 | grep -q "application/json"' "content type"
check 'printf "%s" "$body" | python3 -c "import json,sys; j=json.load(sys.stdin); assert len(j[\"clips\"])==3, j"' "three clips, valid JSON"
check 'printf "%s" "$body" | grep -q "\"n\":\"hdz_0001.mp4\",\"s\":4,\"t\":[0-9]*,\"star\":0,\"fav\":0,\"thumb\":1"' "clip fields"
check 'printf "%s" "$body" | grep -q "\"n\":\"hot_hdz_0002.ts\",\"s\":8,\"t\":[0-9]*,\"star\":0,\"fav\":1"' "favourite"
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

[ $fail = 0 ] && echo "clips cgi: all tests passed"
exit $fail
