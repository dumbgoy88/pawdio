#!/usr/bin/env bash
# Run a command inside a private PipeWire + WirePlumber + pipewire-pulse session with
# virtual devices only. Nothing here can reach the real sound cards or the user's session:
# the runtime, config, state and D-Bus session are all private and ALSA is disabled.
#
#   tests/sandbox.sh <command> [args...]
set -uo pipefail
here=$(cd "$(dirname "$0")" && pwd)
if [[ -z ${PAWDIO_SANDBOX:-} ]]; then
    # The private environment comes first, so the bus and everything it starts inherit it.
    root=$(mktemp -d "${TMPDIR:-/tmp}/pawdio-sandbox.XXXXXX")
    export PAWDIO_SANDBOX=$root
    export XDG_RUNTIME_DIR=$root/run XDG_CONFIG_HOME=$root/config XDG_STATE_HOME=$root/state \
           XDG_CACHE_HOME=$root/cache XDG_DATA_HOME=$root/data
    unset PULSE_SERVER PIPEWIRE_REMOTE PIPEWIRE_RUNTIME_DIR PULSE_RUNTIME_PATH DISPLAY WAYLAND_DISPLAY DBUS_SESSION_BUS_ADDRESS
    mkdir -p "$XDG_RUNTIME_DIR"; chmod 700 "$XDG_RUNTIME_DIR"
    dbus-run-session --config-file="$here/sandbox/bus.conf" -- "$0" "$@"; rc=$?
    rm -rf -- "$root"; exit $rc
fi
root=$PAWDIO_SANDBOX
export QT_QPA_PLATFORM=${QT_QPA_PLATFORM:-offscreen}
mkdir -p "$XDG_RUNTIME_DIR" "$XDG_CONFIG_HOME"/{pipewire/pipewire.conf.d,wireplumber/wireplumber.conf.d} \
         "$XDG_STATE_HOME" "$XDG_CACHE_HOME" "$XDG_DATA_HOME"
cp "$here/sandbox/devices.conf" "$XDG_CONFIG_HOME/pipewire/pipewire.conf.d/"
cp "$here/sandbox/no-hardware.conf" "$XDG_CONFIG_HOME/wireplumber/wireplumber.conf.d/"

# Tests restart parts of the server through this helper.
cat > "$root/server" <<'S'
#!/usr/bin/env bash
stop() { for p in pulse wp pw; do [[ -f $PAWDIO_SANDBOX/$p.pid ]] && kill "$(<"$PAWDIO_SANDBOX/$p.pid")" 2>/dev/null; done; sleep 0.3; }
start() {
    pipewire >"$PAWDIO_SANDBOX/pw.log" 2>&1 & echo $! >"$PAWDIO_SANDBOX/pw.pid"
    for _ in {1..50}; do [[ -S $XDG_RUNTIME_DIR/pipewire-0 ]] && break; sleep 0.05; done
    wireplumber >"$PAWDIO_SANDBOX/wp.log" 2>&1 & echo $! >"$PAWDIO_SANDBOX/wp.pid"
    pipewire-pulse >"$PAWDIO_SANDBOX/pulse.log" 2>&1 & echo $! >"$PAWDIO_SANDBOX/pulse.pid"
    for _ in {1..100}; do [[ $(pactl get-default-sink 2>/dev/null) == test_* ]] && return 0; sleep 0.05; done
    echo "sandbox: audio server did not start" >&2; cat "$PAWDIO_SANDBOX"/*.log >&2; return 1
}
case $1 in start) start ;; stop) stop ;; restart) stop; start ;; esac
S
chmod +x "$root/server"
cleanup() {
    gdbus call --session --timeout 2 -d org.pawdio.Pawdio -o /Control -m org.pawdio.Control.Quit >/dev/null 2>&1 || true
    gdbus call --session --timeout 2 -d org.pawdio.Engine -o /Engine -m org.pawdio.Engine.Quit >/dev/null 2>&1 || true
    "$root/server" stop || true
}
trap cleanup EXIT
"$root/server" start
"$@"
