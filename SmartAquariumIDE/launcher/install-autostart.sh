#!/bin/bash
set -eu
DIR="$(cd "$(dirname "$0")" && pwd -P)"
export PATH=/usr/local/bin:/usr/bin:/bin
mode="${1:-install}"
case "$mode" in install|--remove) ;; *) echo "Usage: $0 [--remove]" >&2; exit 2 ;; esac
tmp="$(mktemp)"
err="$(mktemp)"
trap 'rm -f "$tmp" "$err" "$tmp.new"' EXIT
if ! crontab -l > "$tmp" 2> "$err"; then
  if ! grep -qi 'no crontab' "$err"; then cat "$err" >&2; exit 1; fi
  : > "$tmp"
fi
if [ ! -e "$DIR/crontab-before-install.txt" ]; then
  (umask 077; cp "$tmp" "$DIR/crontab-before-install.txt")
fi
awk 'index($0, "# smart-aquarium-autostart") == 0 { print }' "$tmp" > "$tmp.new"
if [ "$mode" = install ]; then
  printf '@reboot /bin/bash "%s/start.sh" # smart-aquarium-autostart\n' "$DIR" >> "$tmp.new"
  printf '* * * * * /bin/bash "%s/start.sh" # smart-aquarium-autostart\n' "$DIR" >> "$tmp.new"
fi
crontab "$tmp.new"
if [ "$mode" = install ]; then
  /bin/bash "$DIR/start.sh"
  echo "Aquarium autostart enabled."
else
  if [ -f "$DIR/supervisor.pid" ]; then
    pid="$(cat "$DIR/supervisor.pid")"
    case "$pid" in
      ''|*[!0-9]*) echo "Invalid supervisor PID" >&2; exit 1 ;;
    esac
    if [ -r "/proc/$pid/cmdline" ] && tr '\0' ' ' < "/proc/$pid/cmdline" | grep -Fq "$DIR/supervise.sh"; then
      kill "$pid"
    fi
  fi
  echo "Aquarium autostart removed."
fi
