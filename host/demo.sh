#!/bin/bash
# demo.sh - Mirror Trap on a running QNX 8.0 target (QEMU), driven over ssh on 127.0.0.1.
# Needs: VMKEY (ssh private key for root on the VM). Optional: PORT, KNOWN, BIN, N.
set -u
VMKEY=${VMKEY:?set VMKEY}; PORT=${PORT:-2222}; N=${N:-1000}
BIN=${BIN:-$(cd "$(dirname "$0")/.." && pwd)}
KNOWN=${KNOWN:-$(dirname "$VMKEY")/known_hosts}
O=(-i "$VMKEY" -o UserKnownHostsFile="$KNOWN" -o LogLevel=ERROR -o BatchMode=yes -o ConnectTimeout=8)
vm()  { ssh "${O[@]}" -p "$PORT" root@127.0.0.1 "$@"; }
say() { printf '\n== %s\n' "$*"; }
run() { echo "\$ $*"; vm "cd /data/mirror_trap && ./$*"; }

vm "slay -f mt_gate mt_rig >/dev/null 2>&1; mkdir -p /data/mirror_trap"
scp -q -P "$PORT" "${O[@]}" "$BIN/mt_rig" "$BIN/mt_gate" "$BIN/mtctl" "$BIN/mt_campaign" root@127.0.0.1:/data/mirror_trap/
echo "\$ uname -a"; vm uname -a
vm "cd /data/mirror_trap && (nohup ./mt_rig </dev/null >rig.log 2>&1 &) && sleep 1 && (nohup ./mt_gate </dev/null >gate.log 2>&1 &) && sleep 1"

say "Power-on: nobody has proven anything yet"
run mtctl move

say "Scene 1: wired correctly"
run mtctl rig ok
run mtctl selftest
run mtctl move

say "Scene 2: left and right sensor cables swapped"
run mtctl rig swap
run mtctl selftest
run mtctl move

say "Scene 2b: camera mirrored AND motor leads reversed"
run mtctl rig mirror,invert
run mtctl selftest
run mtctl move

say "Scene 3: the reference target is missing"
run mtctl rig ok noref
run mtctl selftest
run mtctl move

say "Scene 3b: a loose connector, then a rig that does not answer"
run mtctl rig ok flaky
run mtctl selftest
run mtctl rig swap silent
run mtctl selftest
run mtctl move

say "Fixed: wired correctly again"
run mtctl rig ok
run mtctl selftest
run mtctl move

say "$N random installations on the QNX target"
run mt_campaign "$N"
vm "slay -f mt_gate mt_rig >/dev/null 2>&1"
