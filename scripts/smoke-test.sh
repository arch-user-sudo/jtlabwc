#!/usr/bin/env bash
set -euo pipefail

# Smoke/fuzz test for jtlabwc.
# Runs an isolated headless instance (temp runtime dir/home/config) so it does not
# touch the user's real session. Exercises the control socket heavily.

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BIN="${1:-$ROOT/jtlabwc}"
if [[ ! -x "$BIN" ]]; then
  echo "binary not found/executable: $BIN" >&2
  exit 2
fi

SMOKE="$(mktemp -d /tmp/opencode/jtlabwc-smoke.XXXXXX)"
CFG="$SMOKE/cfg"
HOME_DIR="$SMOKE/home"
XDG="$SMOKE/xdg"
BIN_DIR="$SMOKE/bin"
LOG="$SMOKE/jtlabwc.log"
mkdir -p "$CFG" "$HOME_DIR/.config" "$XDG" "$BIN_DIR"

# Dummy autostart/session commands so the compositor can't spawn real session apps.
for cmd in jtlab jtstartup jtwpi jtpolkit jterm jthub dbus-update-activation-environment systemctl; do
  cat > "$BIN_DIR/$cmd" <<'SH'
#!/bin/sh
exit 0
SH
  chmod +x "$BIN_DIR/$cmd"
done

cleanup() {
  local status=$?
  if [[ -n "${PID:-}" ]] && kill -0 "$PID" 2>/dev/null; then
    kill "$PID" 2>/dev/null || true
    for _ in 1 2 3 4 5; do
      kill -0 "$PID" 2>/dev/null || break
      sleep 0.2
    done
    kill -9 "$PID" 2>/dev/null || true
  fi
  if [[ $status -ne 0 ]]; then
    echo "--- jtlabwc log tail ---" >&2
    tail -120 "$LOG" >&2 || true
    echo "--- smoke dir: $SMOKE ---" >&2
  else
    rm -rf "$SMOKE"
  fi
  exit $status
}
trap cleanup EXIT

env -i \
  HOME="$HOME_DIR" \
  XDG_CONFIG_HOME="$HOME_DIR/.config" \
  XDG_RUNTIME_DIR="$XDG" \
  PATH="$BIN_DIR:/usr/bin:/bin" \
  WLR_BACKENDS="${WLR_BACKENDS:-headless}" \
  WLR_RENDERERS="${WLR_RENDERERS:-pixman}" \
  LABWC_UPDATE_ACTIVATION_ENV=0 \
  LANG=C.UTF-8 \
  ASAN_OPTIONS="${ASAN_OPTIONS:-detect_leaks=0:abort_on_error=1:handle_segv=0:handle_sigill=0}" \
  UBSAN_OPTIONS="${UBSAN_OPTIONS:-print_stacktrace=1:halt_on_error=1}" \
  "$BIN" -C "$CFG" >"$LOG" 2>&1 &
PID=$!

SOCK="$XDG/jtlabwc-ctl.sock"
for _ in $(seq 1 100); do
  [[ -S "$SOCK" ]] && break
  kill -0 "$PID" 2>/dev/null || { echo "compositor exited during startup" >&2; exit 1; }
  sleep 0.05
done
[[ -S "$SOCK" ]] || { echo "control socket not created: $SOCK" >&2; exit 1; }

python3 - "$SOCK" "$PID" <<'PY'
import os, random, socket, string, sys, time

sock_path = sys.argv[1]
pid = int(sys.argv[2])

random.seed(0)

def alive():
    try:
        os.kill(pid, 0)
        return True
    except OSError:
        return False

def send_line(line, expect_alive=True):
    try:
        s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        s.settimeout(0.5)
        s.connect(sock_path)
        if isinstance(line, str):
            line = line.encode('utf-8', 'surrogatepass')
        s.sendall(line + b'\n')
        try:
            s.shutdown(socket.SHUT_WR)
        except OSError:
            pass
        time.sleep(0.01)
        s.close()
    except OSError as e:
        if not alive():
            raise SystemExit('compositor died after: %r (%s)' % (line[:120], e))
        # transient socket backpressure/refusal is not a compositor crash
        return
    if expect_alive and not alive():
        raise SystemExit('compositor died after: %r' % (line[:120],))

def send_raw(data):
    try:
        s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        s.settimeout(0.5)
        s.connect(sock_path)
        s.sendall(data)
        try:
            s.shutdown(socket.SHUT_WR)
        except OSError:
            pass
        time.sleep(0.01)
        s.close()
    except OSError as e:
        if not alive():
            raise SystemExit('compositor died after raw send (%d bytes): %s' % (len(data), e))
        return
    if not alive():
        raise SystemExit('compositor died after raw send (%d bytes)' % len(data))

# Valid commands
valid = [
    'accent ff00aa', 'accent #00ff00', 'accent 0x11223344',
    'close 112233', 'snap 445566', 'reset', 'fonts', 'reload',
    'show-desktop', 'showdesktop',
    'rainbow on', 'rainbow off', 'rainbow toggle', 'rainbow',
    'pointer move 0 0', 'pointer move 1 -1', 'pointer move 12.5 -3.25',
    'pointer abs 100 100', 'pointer abs 0 0',
    'pointer button left down', 'pointer button left up',
    'pointer button right click', 'pointer button middle click',
    'pointer click left', 'pointer click right',
    'pointer scroll 0 -15', 'pointer scroll 0 15', 'pointer scroll 15 0 wheel',
    'pointer scroll 1 -1 finger', 'pointer scroll stop',
    'key a tap', 'key Return tap', 'key shift down', 'key shift up',
    'key tab press', 'key tab release',
    'text hello', 'text Hello, world!', 'text 12345',
    'hub', # exercises jtlabwc_hub_ctl nonblocking connect fail-fast path
]
for cmd in valid:
    send_line(cmd)

# Malformed / edge cases
edges = [
    '', '   ', '\t', 'unknown', 'accent', 'accent nope', 'accent 12', 'accent 123456789',
    'pointer', 'pointer move', 'pointer move x y', 'pointer move 1', 'pointer abs nan inf',
    'pointer button nope down', 'pointer scroll x y nope', 'key', 'key nosuch tap', 'text',
    'rainbow maybe', 'close', 'snap', 'hub extra args',
    'pointer move ' + '9'*200 + ' 1',
    'key ' + 'A'*200 + ' tap',
    'text ' + 'x'*400,
]
for cmd in edges:
    send_line(cmd)

# Overlong line discard + recovery
send_raw(b'A' * 600 + b'\n')
send_line('accent 00ff00')  # must still be processed

# Binary / weird bytes (keep newline-delimited)
for _ in range(100):
    n = random.randint(1, 200)
    data = bytes(random.getrandbits(8) for _ in range(n)).replace(b'\n', b' ') + b'\n'
    send_raw(data)
if not alive():
    raise SystemExit('compositor died during binary fuzz')

# Rapid-fire valid commands over many connections
for i in range(200):
    cmd = valid[i % len(valid)]
    send_line(cmd)
if not alive():
    raise SystemExit('compositor died during rapid-fire')

# Burst many commands in one connection
try:
    s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    s.settimeout(1.0)
    s.connect(sock_path)
    for i in range(200):
        s.sendall((valid[i % len(valid)] + '\n').encode())
    s.close()
except OSError as e:
    if not alive():
        raise SystemExit('compositor died during burst: %s' % e)
time.sleep(0.2)
if not alive():
    raise SystemExit('compositor died during burst')

# Partial line / reconnect churn
for _ in range(50):
    try:
        s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        s.settimeout(0.5)
        s.connect(sock_path)
        s.sendall(b'pointer move 1')
        time.sleep(0.01)
        s.sendall(b' 1\n')
        s.close()
    except OSError as e:
        if not alive():
            raise SystemExit('compositor died during reconnect churn: %s' % e)
if not alive():
    raise SystemExit('compositor died during reconnect churn')

print('python smoke: OK')
PY

# Confirm control socket is still responsive after fuzz.
python3 - "$SOCK" <<'PY'
import socket, sys, time
sock_path = sys.argv[1]
s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
s.settimeout(1.0)
s.connect(sock_path)
s.sendall(b'accent 336699\n')
s.close()
print('post-fuzz connect: OK')
PY

if ! kill -0 "$PID" 2>/dev/null; then
  echo "compositor is not running after tests" >&2
  exit 1
fi

echo "smoke test: PASS (pid $PID, socket $SOCK)"
