#!/bin/sh
# Finds the newest firmware on GitHub and downloads it to the SD card, where
# Firmware > Update Goggle picks it up. Never flashes anything itself.
#
#   gh_update.sh check    <prefix>   latest release's .bin starting <prefix>-
#   gh_update.sh download <prefix>   fetch it to the SD card (check first)
#
# Progress and results go to $DIR/status as key=value lines for the UI.
# The repository is WrathPak/hdzero-goggle unless the first owner/name line of
# lumen/update.txt on the SD card names another.

APP=${LUMEN_APP:-/mnt/app}
SD=${LUMEN_SD:-/mnt/extsd}
DIR=${LUMEN_UPDATE_DIR:-/tmp/lumen_update}
CURL=${LUMEN_CURL:-curl}
CA=${LUMEN_CA:-$APP/script/github-ca.pem}
REPO=WrathPak/hdzero-goggle

cmd=$1
prefix=$2
mkdir -p "$DIR"

status() { printf '%s\n' "$@" > "$DIR/status.tmp" && mv "$DIR/status.tmp" "$DIR/status"; }
fail() { status state=error "msg=$1"; exit 1; }

case "$prefix" in
    HDZERO_[A-Z0-9]*) ;;
    *) fail "bad firmware name" ;;
esac

if [ -f "$SD/lumen/update.txt" ]; then
    r=$(tr -d '\r' < "$SD/lumen/update.txt" | grep -m1 -E '^[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+$')
    [ -n "$r" ] && REPO=$r
fi

get() { # url outfile [extra curl args]
    url=$1 out=$2
    shift 2
    "$CURL" -sS -f -L --cacert "$CA" --connect-timeout 15 -A lumen-goggles "$@" -o "$out" "$url" 2> "$DIR/curl.err"
}

case "$cmd" in
check)
    status state=checking "repo=$REPO"
    get "https://api.github.com/repos/$REPO/releases/latest" "$DIR/release.json" \
        -m 30 -H 'Accept: application/vnd.github+json' ||
        fail "$(grep -q 404 "$DIR/curl.err" && echo "no releases on $REPO" || echo "cannot reach GitHub - is Wi-Fi on with internet?")"

    # The API answers with compact JSON on one line: put each field on its own
    # line (no value we read contains a comma or brace).
    tr ',{}' '\n\n\n' < "$DIR/release.json" > "$DIR/release.lines"
    tag=$(sed -n 's/^ *"tag_name": *"\([^"]*\)".*/\1/p' "$DIR/release.lines" | head -1)
    # Each asset lists name, then size, then browser_download_url.
    awk -v pre="$prefix-" '
        /"name": *"/ { n = $0; sub(/^[^:]*: *"/, "", n); sub(/".*/, "", n)
                       want = (index(n, pre) == 1 && n ~ /\.bin$/) ? n : "" }
        want != "" && /"size": *[0-9]/ { s = $0; gsub(/[^0-9]/, "", s) }
        want != "" && /"browser_download_url": *"/ {
            u = $0; sub(/^[^:]*: *"/, "", u); sub(/".*/, "", u)
            print "name=" want; print "size=" s; print "url=" u; exit }
    ' "$DIR/release.lines" > "$DIR/asset"

    name=$(sed -n 's/^name=//p' "$DIR/asset")
    case "$name" in
        "") fail "release $tag has no $prefix file" ;;
        */* | .*) fail "unexpected file name" ;;
    esac
    url=$(sed -n 's/^url=//p' "$DIR/asset")
    case "$url" in
        https://github.com/*) ;;
        *) fail "unexpected download address" ;;
    esac
    status state=ready "repo=$REPO" "tag=$tag" "name=$name" "size=$(sed -n 's/^size=//p' "$DIR/asset")" \
        "have=$([ -f "$SD/$name" ] && echo 1 || echo 0)"
    ;;

download)
    [ -f "$DIR/asset" ] || fail "check for updates first"
    name=$(sed -n 's/^name=//p' "$DIR/asset")
    size=$(sed -n 's/^size=//p' "$DIR/asset")
    url=$(sed -n 's/^url=//p' "$DIR/asset")
    [ -d "$SD" ] || fail "no SD card"
    free_kb=$(df -k "$SD" 2>/dev/null | awk 'NR == 2 { print $4 }')
    [ -n "$free_kb" ] && [ "$free_kb" -lt $((size / 1024 + 1024)) ] && fail "not enough space on the SD card"

    status state=downloading "name=$name" "size=$size"
    rm -f "$SD/$name.part"
    get "$url" "$SD/$name.part" -m 900 || { rm -f "$SD/$name.part"; fail "download failed"; }
    got=$(wc -c < "$SD/$name.part" | tr -d ' ')
    [ "$got" = "$size" ] || { rm -f "$SD/$name.part"; fail "download incomplete ($got of $size bytes)"; }
    mv "$SD/$name.part" "$SD/$name" && sync
    status state=done "name=$name" "size=$size"
    ;;

*)
    fail "usage: gh_update.sh check|download <prefix>"
    ;;
esac
