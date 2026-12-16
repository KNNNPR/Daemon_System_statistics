#!/bin/bash
set -euo pipefail
daemon=$1
tmp=$(mktemp -d)
pid=""
cleanup() {
    if [[ -n "$pid" ]]; then kill -TERM "$pid" 2>/dev/null || true; wait "$pid" || true; fi
    rm -rf -- "$tmp"
}
trap cleanup EXIT
cd "$tmp"
sed -e 's/interval_seconds=.*/interval_seconds=1/' \
    -e 's/memory_percent=.*/memory_percent=0.0001/' "$2" > test.conf
"$daemon" test.conf test.log &
pid=$!
for i in {1..60}; do
    if [[ -f test.log ]] && [[ $(grep -c ' DATA ' test.log) -ge 2 ]]; then break; fi
    sleep 0.1
done
if "$daemon" test.conf test.log; then exit 1; fi
kill -TERM "$pid"
wait "$pid"
pid=""
grep -q ' START Service started. Sampling interval: 1 s' test.log
grep -Eq ' DATA CPU=[0-9.]+% RAM=[0-9.]+% DISK=[0-9.]+% NET=[0-9.]+MiB/s' test.log
[[ $(grep -c ' DATA ' test.log) -ge 2 ]]
[[ $(grep -c ' ALERT Memory:' test.log) -eq 1 ]]
grep -q ' STOP Service stopped' test.log
[[ $(stat -c %a test.log) == 640 ]]
sed -i 's/interval_seconds=1/interval_seconds=0/' test.conf
if "$daemon" test.conf test.log; then exit 1; fi
grep -q ' ERROR Missing or invalid setting: interval_seconds' test.log
