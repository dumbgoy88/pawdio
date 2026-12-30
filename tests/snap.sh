#!/usr/bin/env bash
# Render the real interface inside the sandbox: tests/snap.sh <outdir> [pages...]
# Uses the desktop's palette and fonts, but none of its audio.
out=$(realpath -m "$1"); shift
root=$(cd "$(dirname "$0")/.." && pwd)
export PAWDIO_KDEGLOBALS=$HOME/.config/kdeglobals SNAP_OUT=$out SNAP_PAGES="$*" SNAP_ROOT=$root SNAP_FONTS=$HOME/.local/share/fonts SNAP_ICONS=$HOME/.local/share/icons
exec "$root/tests/sandbox.sh" bash -c '
    cp "$PAWDIO_KDEGLOBALS" "$XDG_CONFIG_HOME/kdeglobals"; mkdir -p "$XDG_DATA_HOME"
    ln -s "$SNAP_FONTS" "$XDG_DATA_HOME/fonts"; ln -s "$SNAP_ICONS" "$XDG_DATA_HOME/icons"
    [[ -n $SNAP_APPS ]] && ln -s "$SNAP_APPS" "$XDG_DATA_HOME/applications" # menu entries, for the visualizer button
    mkdir -p "$XDG_CONFIG_HOME/pawdio"; [[ -n $SNAP_CONFIG ]] && cp "$SNAP_CONFIG" "$XDG_CONFIG_HOME/pawdio/config.json"
    export LADSPA_PATH=$SNAP_ROOT/build:/usr/lib/ladspa QT_QPA_PLATFORMTHEME=kde QT_QUICK_BACKEND=software XDG_CURRENT_DESKTOP=KDE KDE_SESSION_VERSION=6
    cd "$SNAP_ROOT"; python3 tests/snap_audio.py & p=$!
    for _ in {1..150}; do [[ $(pactl list short sink-inputs | wc -l) -ge 4 ]] && break; sleep 0.1; done; timeout 50 build/pawdio --snapshot "$SNAP_OUT" $SNAP_PAGES 2>&1 | grep -vE "propagateSizeHints|^$"
    kill $p; pkill -P $p; true'
