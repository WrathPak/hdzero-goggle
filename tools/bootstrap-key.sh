#!/bin/bash
# One-time setup: put this PC's SSH key on the goggles' SD card and flash
# the newest build (which installs that key every time SSH starts).
# Asks for the goggles' root password once.
# Usage: tools/bootstrap-key.sh <goggle-ip>
set -euo pipefail
IP="${1:?usage: $0 <goggle-ip>}"
HERE="$(cd "$(dirname "$0")" && pwd)"
BIN="$(ls -t "$HERE"/../build_boxpro/out/HDZERO_BOXPRO-*.bin | head -1)"
NAME="$(basename "$BIN")"
SOCK="/tmp/goggle-ssh-$$"
OPTS=(-o UserKnownHostsFile="$HERE/.goggle_known_hosts" -o StrictHostKeyChecking=accept-new
      -o ControlPath="$SOCK" -o ConnectTimeout=5)

# One master connection, so the password is typed only once.
ssh "${OPTS[@]}" -o ControlMaster=yes -o ControlPersist=120 -fN "root@$IP"
trap 'ssh "${OPTS[@]}" -O exit "root@$IP" 2>/dev/null || true' EXIT

echo ">> installing key on SD card"
ssh "${OPTS[@]}" "root@$IP" "cat > /mnt/extsd/authorized_keys" < ~/.ssh/id_ed25519.pub

echo ">> sending $NAME"
ssh "${OPTS[@]}" "root@$IP" "rm -f /mnt/extsd/HDZERO_BOXPRO*.bin; cat > /mnt/extsd/$NAME" < "$BIN"
LOCAL=$(sha256sum "$BIN" | cut -d' ' -f1)
REMOTE=$(ssh "${OPTS[@]}" "root@$IP" "sha256sum /mnt/extsd/$NAME" | cut -d' ' -f1)
[ "$LOCAL" = "$REMOTE" ] || { echo "!! checksum mismatch, not flashing"; exit 1; }

echo ">> checksum ok, flashing - do not power off the goggles"
ssh "${OPTS[@]}" "root@$IP" "sync; /mnt/app/script/update_boxpro.sh /mnt/extsd/$NAME" | tail -3
ssh "${OPTS[@]}" "root@$IP" "sync"
# A soft reboot leaves the screen black; the menu also asks for a repower.
echo ">> done. Unplug the goggles' power, wait 10 s, then plug it back in."
