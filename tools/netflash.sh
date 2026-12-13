#!/bin/bash
# Flash a BoxPro build over Wi-Fi through the goggles' SSH server.
# Usage: tools/netflash.sh <goggle-ip> [path/to/HDZERO_BOXPRO-*.bin]
# The goggles need Wi-Fi in Station mode with SSH turned on (Wi-Fi page).
# With no bin given, flashes the newest build in build_boxpro/out.
set -euo pipefail
IP="${1:?usage: $0 <goggle-ip> [bin]}"
HERE="$(cd "$(dirname "$0")" && pwd)"
BIN="${2:-$(ls -t "$HERE"/../build_boxpro/out/HDZERO_BOXPRO-*.bin | head -1)}"
NAME="$(basename "$BIN")"
OPTS=(-o StrictHostKeyChecking=accept-new -o UserKnownHostsFile="$HERE/.goggle_known_hosts" -o ConnectTimeout=5)

echo ">> $NAME -> $IP"
ssh "${OPTS[@]}" "root@$IP" "rm -f /mnt/extsd/HDZERO_BOXPRO*.bin"
# Dropbear has no SFTP server, so use legacy scp protocol (-O).
scp -O "${OPTS[@]}" "$BIN" "root@$IP:/mnt/extsd/$NAME"

LOCAL=$(sha256sum "$BIN" | cut -d' ' -f1)
REMOTE=$(ssh "${OPTS[@]}" "root@$IP" "sha256sum /mnt/extsd/$NAME" | cut -d' ' -f1)
if [ "$LOCAL" != "$REMOTE" ]; then
  echo "!! checksum mismatch, not flashing"; exit 1
fi

echo ">> checksum ok, flashing - do not power off the goggles"
ssh "${OPTS[@]}" "root@$IP" "sync; /mnt/app/script/update_boxpro.sh /mnt/extsd/$NAME" | tail -5
ssh "${OPTS[@]}" "root@$IP" "sync"
# A soft reboot leaves the screen black; the menu also asks for a repower.
echo ">> done. Unplug the goggles' power, wait 10 s, then plug it back in."
