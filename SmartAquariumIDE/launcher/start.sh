#!/bin/bash
set -u
DIR="$(cd "$(dirname "$0")" && pwd -P)"
export PATH=/usr/local/bin:/usr/bin:/bin
if ! flock -n "$DIR/supervisor.lock" -c ':'; then
  exit 0
fi
if curl -fsS --max-time 2 http://127.0.0.1:8080/api/state > /dev/null 2>&1; then
  exit 0
fi
nohup /bin/bash "$DIR/supervise.sh" >> "$DIR/launcher.log" 2>&1 < /dev/null &
