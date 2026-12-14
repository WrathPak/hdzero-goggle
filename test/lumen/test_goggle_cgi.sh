#!/bin/sh
# Host test for the phone settings CGI (mkapp/app/www/cgi-bin/goggle), with a
# stand-in for the goggle app's side (src/core/web_ctl.c) answering requests.
set -u
CGI="$(cd "$(dirname "$0")/../.." && pwd)/mkapp/app/www/cgi-bin/goggle"
T=$(mktemp -d)
fail=0
check() { if ! eval "$1"; then echo "FAIL: $2"; fail=1; fi; }
run() { LUMEN_WEB_CTL="$T/ctl" LUMEN_FLIGHTS="$T/flights.csv" QUERY_STRING="$1" REQUEST_METHOD="$2" sh "$CGI"; }

# Goggles not running yet.
check 'run "" GET | grep -q "not ready"' "no state yet"
check 'run "k=fans.top&v=3" POST | grep -q "not ready"' "no app yet"

mkdir -p "$T/ctl"
printf '{"source":"hdzero","channel":"R1"}\n' > "$T/ctl/state.json"
out=$(run "" GET)
check 'printf "%s" "$out" | head -n1 | grep -q "application/json"' "content type"
check 'printf "%s" "$out" | grep -q "\"channel\":\"R1\""' "state passed through"

# Stand-in app: answers ok, except "bad" values, and records what it got.
(
    end=$(($(date +%s) + 20))
    while [ "$(date +%s)" -lt $end ] && [ ! -e "$T/stop" ]; do
        for r in "$T"/ctl/req.*; do
            [ -f "$r" ] || continue
            id=${r##*req.}
            line=$(cat "$r"); rm -f "$r"
            echo "$line" >> "$T/got"
            case "$line" in *=bad) printf 'bad value\n' ;; *) printf 'ok\n' ;; esac > "$T/ctl/res.tmp"
            mv "$T/ctl/res.tmp" "$T/ctl/res.$id"
        done
        sleep 0.05
    done
) &
APP=$!

check 'run "k=fans.top&v=3" POST | grep -q "\"ok\":true"' "change applied"
check 'grep -qx "fans.top=3" "$T/got"' "request reached the app"
check 'run "k=hdz&v=0.5" POST | grep -q "\"ok\":true"' "channel"
check 'run "k=clock&v=2026-12-14_15:02:11" POST | grep -q "\"ok\":true"' "clock value"
check 'run "k=power.voltage&v=bad" POST | grep -q "\"error\":\"bad value\""' "app error passed back"
check 'run "k=fans.top&v=3" GET | grep -q "use POST"' "changes need POST"
check 'run "k=fans.top&v=3;reboot" POST | grep -q "bad value"' "value characters checked"
check 'run "k=../x&v=1" POST | grep -q "bad key"' "key characters checked"
check 'run "k=fans.top" POST | grep -q "bad request"' "value required"
check '! grep -q "reboot\|\.\./x" "$T/got"' "bad requests never reach the app"
n=$(ls "$T/ctl" | grep -c "^req\.\|^res\.")
check '[ "$n" = 0 ]' "request files cleaned up"

touch "$T/stop"; wait $APP 2>/dev/null

# No answer from the app: times out with a message, leaves nothing behind.
out=$(run "k=fans.top&v=3" POST)
check 'printf "%s" "$out" | grep -q "did not answer"' "timeout"
check '[ -z "$(ls "$T/ctl" | grep "^req\.")" ]' "timed-out request removed"

# Flight list: newest first, bad lines skipped.
printf '%s\n' '2026-12-13 20:00:00,300,R2,a.mp4' 'oops' '2026-12-14 15:02:11,183,R1,b.mp4' '2026-12-14 16:00:00,x,R1,c.mp4' > "$T/flights.csv"
out=$(run "flights" GET | sed '1,/^\r*$/d')
check 'printf "%s" "$out" | python3 -c "import json,sys; j=json.load(sys.stdin)[\"flights\"]; assert [f[\"s\"] for f in j]==[183,300], j; assert j[0][\"start\"]==\"2026-12-14 15:02:11\" and j[0][\"ch\"]==\"R1\" and j[0][\"clip\"]==\"b.mp4\", j"' "flight list"
rm -f "$T/flights.csv"
check 'run "flights" GET | grep -q "{\"flights\":\[\]}"' "no flights yet"

rm -rf "$T"
if [ $fail = 0 ]; then echo "goggle cgi: all tests passed"; else exit 1; fi
