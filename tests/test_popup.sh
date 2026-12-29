#!/usr/bin/env bash
# The mixer on a private, invisible KWin session: opens from the tray icon through the real
# StatusNotifierItem interface, and reports where the compositor put it.
#   tests/test_popup.sh [scale] [outputs]
scale=${1:-1}; outputs=${2:-1}
root=$(cd "$(dirname "$0")/.." && pwd)
export SCALE=$scale OUTPUTS=$outputs ROOT=$root
exec "$root/tests/sandbox.sh" bash -c '
    cd "$ROOT"; export QT_QPA_PLATFORM=wayland WAYLAND_DISPLAY=pawdio-test KWIN_SCREENSHOT_NO_PERMISSION_CHECKS=1
    env -u QT_QPA_PLATFORM kwin_wayland --virtual --socket pawdio-test --width 1920 --height 1080 --output-count "$OUTPUTS" --no-lockscreen --no-global-shortcuts >"$PAWDIO_SANDBOX/kwin.log" 2>&1 & k=$!
    for _ in {1..80}; do [[ -S $XDG_RUNTIME_DIR/pawdio-test ]] && break; sleep 0.1; done
    if [[ $SCALE != 1 ]]; then # only ever this private compositor: WAYLAND_DISPLAY is set above
        o=$(KSCREEN_BACKEND_INPROCESS=1 kscreen-doctor -o | sed "s/\x1b\[[0-9;]*m//g" | sed -n "s/^Output: *[0-9]* \([^ ]*\).*/\1/p" | head -1)
        KSCREEN_BACKEND_INPROCESS=1 kscreen-doctor "output.$o.scale.$SCALE" >/dev/null; sleep 0.5
    fi
    python3 tests/tray_host.py & h=$!; sleep 0.3
    python3 tests/popup_check.py; rc=$?
    kill $k $h; wait $k 2>/dev/null; exit $rc'
