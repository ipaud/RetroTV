#!/usr/bin/env bash
# Starts RETROTV Server. The first run creates .venv, installs requirements.txt, writes
# config/channels.json from the example and makes the synthetic demo clip (no third-party
# content).
#
#   server/run.sh           127.0.0.1:8080, this computer only (curl, tests)
#   server/run.sh --lan     0.0.0.0:8080 + announces retrotv-server.local, so the TV can reach it.
#                           Home network only: never forward this port to the Internet.
#   PAUTV_PORT=9000 server/run.sh --lan
set -euo pipefail
cd "$(dirname "$0")"

# The pinned FastAPI needs Python 3.10+, and macOS's own python3 is 3.9: take the first new
# enough one, and rebuild a .venv an older one made.
new_enough() { "$1" -c 'import sys; sys.exit(sys.version_info < (3, 10))' 2>/dev/null; }
python=""
for p in "${PYTHON:-}" python3 python3.14 python3.13 python3.12 python3.11 python3.10; do
  if [[ -n "$p" ]] && command -v "$p" >/dev/null && new_enough "$p"; then python="$p"; break; fi
done
if [[ -z "$python" ]]; then
  echo "RETROTV Server needs Python 3.10 or newer (macOS's python3 is 3.9)." >&2
  echo "Install it with 'brew install python' or from python.org, then run this again." >&2
  exit 1
fi
if ! command -v ffmpeg >/dev/null; then
  echo "RETROTV Server needs ffmpeg: install it with 'brew install ffmpeg', then run this again." >&2
  exit 1
fi
if [[ ! -x .venv/bin/python ]] || ! new_enough .venv/bin/python; then
  rm -rf .venv
  "$python" -m venv .venv
fi
.venv/bin/pip install -q -r requirements.txt

[[ -f config/channels.json ]] || cp config/channels.example.json config/channels.json

if [[ ! -f media/demo/demo.mjpeg ]]; then
  echo "making the demo clip (30 s)..."
  scratch="$(mktemp -d)"
  trap 'rm -rf "$scratch"' EXIT
  ../tools/make_demo_clip.sh "$scratch" 30 >/dev/null
  mkdir -p media/demo
  mv "$scratch"/retrotv/media/demo/demo.mjpeg "$scratch"/retrotv/media/demo/demo.aac media/demo/
  "$python" ../tools/make_index.py media/demo/demo.mjpeg
fi

host=127.0.0.1
announce=0
if [[ "${1:-}" == "--lan" ]]; then
  host=0.0.0.0
  announce=1
fi
export PAUTV_PORT="${PAUTV_PORT:-8080}"

# On macOS the system's own responder announces the name: python-zeroconf's answers can fail
# there (Errno 49 on Macs with VPN/VM interfaces) and the TV then logs "cannot resolve". The
# announcer goes when the server does.
announce_with_macos() {
  local iface ip server_pid=$$
  iface="$(route -n get default 2>/dev/null | awk '/interface:/{print $2}')"
  ip="$(ipconfig getifaddr "$iface" 2>/dev/null)" || return 1
  [[ -n "$ip" ]] || return 1
  (
    dns-sd -P "RETROTV Server" _http._tcp local "$PAUTV_PORT" retrotv-server.local "$ip" >/dev/null &
    announcer=$!
    while kill -0 "$server_pid" 2>/dev/null; do sleep 2; done
    kill "$announcer" 2>/dev/null
  ) &
  # ponytail: the IP is read once; if DHCP changes it, restart run.sh
  echo "announced retrotv-server.local -> $ip:$PAUTV_PORT (macOS dns-sd)"
}
if [[ "$announce" == 1 && "$(uname)" == Darwin ]] && command -v dns-sd >/dev/null && announce_with_macos; then
  announce=0
fi
export PAUTV_ANNOUNCE="$announce"
# Streams never end on their own: on Ctrl+C, give them 1 s and then cut them (the TV sees the
# connection close and shows NO SIGNAL) instead of waiting forever for the TV to hang up.
exec .venv/bin/uvicorn app.main:create_app --factory --host "$host" --port "$PAUTV_PORT" \
  --timeout-graceful-shutdown 1
