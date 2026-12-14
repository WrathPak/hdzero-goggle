#!/bin/sh
# Host test for the phone stats CGI (mkapp/app/www/cgi-bin/flights).
set -u
CGI="$(cd "$(dirname "$0")/../.." && pwd)/mkapp/app/www/cgi-bin/flights"
T=$(mktemp -d)
fail=0
check() { if ! eval "$1"; then echo "FAIL: $2"; fail=1; fi; }
run() { LUMEN_DIR="$T" QUERY_STRING="$1" sh "$CGI"; }
body() { run "$1" | sed '1,/^\r*$/d'; }

check '[ -z "$(body "")" ]' "no log yet: empty"
check 'run "" | head -n1 | grep -q "text/plain"' "content type"

printf '2026-12-14 15:02:11,183,R1,hdz_012.mp4\n' > "$T/flights.csv"
check '[ "$(body "")" = "2026-12-14 15:02:11,183,R1,hdz_012.mp4" ]' "log passed through"

mkdir -p "$T/signal"
printf '0,8,90,1\n1,7,80,1\n' > "$T/signal/hdz_012.csv"
check '[ "$(body "signal=hdz_012.mp4" | wc -l)" = 2 ]' "signal by clip name"
check '[ "$(body "signal=hot_hdz_012.mp4" | wc -l)" = 2 ]' "favourite finds its original samples"
check '[ -z "$(body "signal=hdz_999.mp4")" ]' "unknown clip: empty"
check 'run "signal=../flights.csv" | head -n1 | grep -q "400"' "path refused"
check 'run "signal=.hidden" | head -n1 | grep -q "400"' "dot name refused"

rm -rf "$T"
[ $fail = 0 ] && echo "flights cgi: all tests passed"
exit $fail
