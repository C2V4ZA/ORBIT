#!/usr/bin/env bash
# 1.5 end-to-end test of 24/7 servers: local relay + cloud manager + build/orbit-cloud hosts,
# one console (tests/test_cloud.c) creates servers, joins them and must become Admin.
set -euo pipefail
cd "$(dirname "$0")/.."
make -s build/orbit-cloud build/test-cloud ${MBED:+MBED=$MBED}
ROOT=$(mktemp -d /tmp/orbit-cloud-servers.XXXXXX)
rm -f build/relay-cloud.json
python3 relay/orbit_relay.py --port 31491 --state build/relay-cloud.json > build/relay-cloud.log 2>&1 &
relay=$!
python3 tools/orbit_cloud_manager.py --bin build/orbit-cloud --root "$ROOT" --relay 127.0.0.1:31491 \
    --listen 127.0.0.1 --port 18471 --per-day 2 --max-servers 5 --picture-kb 4096 --lang-dir lang \
    --port-base 32100 > build/manager.log 2>&1 &
manager=$!
trap 'kill $manager $relay 2>/dev/null || true; sleep 1; pkill -f "orbit-cloud $ROOT" || true; rm -rf "$ROOT"' EXIT
for _ in $(seq 50); do grep -q ready build/manager.log 2>/dev/null && grep -q ready build/relay-cloud.log && break; sleep 0.1; done
timeout 180 ./build/test-cloud http://127.0.0.1:18471
echo "status: $(curl -s http://127.0.0.1:18471/v1/status)"
for d in "$ROOT"/[0-9]*; do
    p=$(pgrep -f "orbit-cloud $d " | head -1)
    echo "host $(basename "$d"): $(grep VmRSS /proc/$p/status | tr -s ' ') , disk $(du -sk "$d" | cut -f1) KB"
done
# a crashed host is started again by the manager
first=$(pgrep -f "orbit-cloud $ROOT/1 " | head -1)
kill -9 "$first"
for _ in $(seq 100); do p=$(pgrep -f "orbit-cloud $ROOT/1 " | head -1 || true); [ -n "$p" ] && [ "$p" != "$first" ] && break; sleep 0.1; done
[ -n "$p" ] && [ "$p" != "$first" ]
echo "PASS: a crashed 24/7 host is restarted by the manager"
