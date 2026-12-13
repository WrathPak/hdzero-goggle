#!/bin/bash
# Find hosts on the LAN running an SSH server, print their banner.
# Usage: tools/findgoggle.sh [prefix ...]   e.g. 192.168.4 192.168.5
PREFIXES=("${@:-192.168.4 192.168.5 192.168.6 192.168.7}")
for p in ${PREFIXES[@]}; do
  for h in $(seq 1 254); do
    (
      b=$(timeout 1 bash -c "exec 3<>/dev/tcp/$p.$h/22 && head -c 40 <&3" 2>/dev/null) \
        && echo "$p.$h  ${b//$'\r'/}"
    ) &
  done
  wait
done
