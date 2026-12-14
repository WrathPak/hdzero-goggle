#!/bin/sh
# Live test of mkapp/app/script/gh_update.sh with the goggles' own curl and
# busybox under qemu-arm, against a real GitHub release (network needed).
#   REPO=LVTY-AI/hdzero-goggle sh test_gh_update.sh [download]
set -e
cd "$(dirname "$0")"
REPO_DIR=$(cd ../.. && pwd)
ROOTFS=${ROOTFS:-/root/rootfs}
APP=$REPO_DIR/mkapp/app
BB=$APP/services/busybox/busybox
LIBS=$APP/services/bearssl/lib:$ROOTFS/usr/lib:$ROOTFS/lib
W=$(mktemp -d)
[ -n "$KEEP" ] && echo "work dir: $W" || trap 'rm -rf "$W"' EXIT

# Every tool the script calls resolves to the device's busybox or curl.
mkdir -p "$W/bin" "$W/sd/lumen"
for a in awk sed grep tr wc df mv rm mkdir sync head cat printf; do
    printf '#!/bin/sh\nexec env QEMU_LD_PREFIX=%s qemu-arm %s %s "$@"\n' "$ROOTFS" "$BB" "$a" > "$W/bin/$a"
done
printf '#!/bin/sh\nexec env QEMU_LD_PREFIX=%s qemu-arm -E LD_LIBRARY_PATH=%s %s "$@"\n' \
    "$ROOTFS" "$LIBS" "$APP/services/tinycurl/curl" > "$W/bin/curl"
chmod +x "$W/bin/"*

echo "${REPO:-LVTY-AI/hdzero-goggle}" > "$W/sd/lumen/update.txt"
run() {
    PATH=$W/bin:$PATH LUMEN_APP=$APP LUMEN_SD=$W/sd LUMEN_UPDATE_DIR=$W/upd \
        QEMU_LD_PREFIX=$ROOTFS qemu-arm "$BB" sh "$APP/script/gh_update.sh" "$@" || true
    cat "$W/upd/status"
}

echo "-- check"
run check HDZERO_BOXPRO
grep -q '^state=ready' "$W/upd/status" || { echo FAIL check; exit 1; }
grep -q '^name=HDZERO_BOXPRO-.*\.bin$' "$W/upd/status" || { echo FAIL name; exit 1; }

echo "-- check: unknown goggle type gives a clear error"
run check HDZERO_NOSUCH
grep -q 'has no HDZERO_NOSUCH file' "$W/upd/status" || { echo FAIL missing asset; exit 1; }

echo "-- check: a bad trust list must refuse the connection"
cp "$APP/script/github-ca.pem" "$W/good.pem"
sed -n '1,3p' "$W/good.pem" > "$W/bad.pem"
LUMEN_CA=$W/bad.pem run check HDZERO_BOXPRO
grep -q '^state=error' "$W/upd/status" || { echo FAIL tls not verified; exit 1; }

if [ "$1" = download ]; then
    echo "-- download"
    run check HDZERO_BOXPRO > /dev/null
    run download HDZERO_BOXPRO
    name=$(sed -n 's/^name=//p' "$W/upd/status")
    size=$(sed -n 's/^size=//p' "$W/upd/status")
    grep -q '^state=done' "$W/upd/status" || { echo FAIL download; exit 1; }
    [ "$(wc -c < "$W/sd/$name")" -eq "$size" ] || { echo FAIL size; exit 1; }
    [ ! -e "$W/sd/$name.part" ] || { echo FAIL leftover part; exit 1; }
    echo "downloaded $name ($size bytes)"
fi
echo "gh update: all tests passed"
