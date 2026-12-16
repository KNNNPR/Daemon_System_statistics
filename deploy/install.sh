#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
if (( EUID != 0 )); then echo 'Run sudo bash deploy/install.sh' >&2; exit 1; fi
case "${1:-}" in
    "") build=build ;;
    --daemon-only) build=build-server ;;
    *) echo 'Usage: deploy/install.sh [--daemon-only]' >&2; exit 1 ;;
esac
if [[ ! -x "$build/resource-monitord" || ( "$build" == build && ! -x build/ResourceMonitor ) ]]; then
    echo "Build the project in $build/ first." >&2
    exit 1
fi
systemd-sysusers "$PWD"/deploy/resource-monitor.conf
install -D -o root -g root -m 755 "$build/resource-monitord" /usr/local/bin/resource-monitord
if [[ "$build" == build ]]; then
    install -D -o root -g root -m 755 build/ResourceMonitor /usr/local/bin/ResourceMonitor
fi
if [[ ! -e /etc/resource-monitor.conf ]]; then
    install -o root -g resource-monitor -m 640 monitor.conf /etc/resource-monitor.conf
fi
install -m 644 deploy/resource-monitor.service /etc/systemd/system/resource-monitor.service
systemctl daemon-reload
systemctl enable resource-monitor.service
systemctl restart resource-monitor.service
