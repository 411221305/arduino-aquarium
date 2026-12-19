#!/bin/bash
set -u
DIR="$(cd "$(dirname "$0")" && pwd -P)"
ROOT="$(cd "$DIR/.." && pwd -P)"
export PATH=/usr/local/bin:/usr/bin:/bin
export PYTHONPATH="$ROOT/vendor${PYTHONPATH:+:$PYTHONPATH}"
export PYTHONUNBUFFERED=1
cd "$ROOT" || exit 1

# The lock is held for the lifetime of the supervisor.
exec 9>"$DIR/supervisor.lock"
flock -n 9 || exit 0
echo "$$" > "$DIR/supervisor.pid"
child=""
cleanup() {
  trap - TERM INT
  if [ -n "$child" ]; then
    kill "$child" 2>/dev/null || true
    wait "$child" 2>/dev/null || true
  fi
  rm -f "$DIR/supervisor.pid"
  exit 0
}
trap cleanup TERM INT
delay=3
while true; do
  started=$SECONDS
  echo "$(date -Is) Starting aquarium server"
  /usr/bin/python3 -u server.py &
  child=$!
  echo "$child" > "$ROOT/server.pid"
  wait "$child"
  status=$?
  child=""
  echo "$(date -Is) Server exited ($status); retrying in ${delay}s"
  if (( SECONDS - started > 60 )); then delay=3; fi
  sleep "$delay" &
  child=$!
  wait "$child" || true
  child=""
  if (( delay < 30 )); then delay=$((delay * 2)); fi
  if (( delay > 30 )); then delay=30; fi
done
