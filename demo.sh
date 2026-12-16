#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
cmake -S . -B build -DBUILD_GUI=ON
cmake --build build --parallel 4
mkdir -p build/demo
log="$PWD/build/demo/monitor.log"
./build/resource-monitord monitor.conf "$log" &
pid=$!
cleanup() {
    kill -TERM "$pid" 2>/dev/null || true
    wait "$pid" || true
}
trap cleanup EXIT
for i in {1..50}; do
    kill -0 "$pid" 2>/dev/null || exit 1
    [[ -s "$log" ]] && break
    sleep 0.1
done
./build/ResourceMonitor "$log"
