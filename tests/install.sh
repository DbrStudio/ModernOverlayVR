#!/bin/sh
# Exercise a clean install in each mode without touching the user's EDMC.
set -eu
root=$(CDPATH= cd -P "$(dirname "$0")/.." && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' 0
for mode in openxr openvr both; do
    prefix="$tmp/$mode/app path"
    plugins="$tmp/$mode/EDMC/plugins"
    dest="$plugins/ModernOverlayVR"
    data="$tmp/$mode/EDMC/edmo-vr"
    mkdir -p "$data"
    echo '{}' > "$data/display.json"
    ln -s /usr/bin/python3 "$tmp/$mode/python host"
    "$root/install.sh" --python "$tmp/$mode/python host" --backend "$mode" --prefix "$prefix" --plugins "$plugins"
    test -f "$dest/load.py"
    test "$(cat "$dest/renderer-python")" = "$tmp/$mode/python host"
    test "$(head -1 "$dest/backends")" = "$mode"
    test "$(tail -1 "$dest/backends")" = "$prefix/edmo_openvr"
    if [ "$mode" = openxr ]; then
        test ! -f "$prefix/edmo_openvr"
    else
        "$prefix/edmo_openvr" --help
    fi
    if [ "$mode" = openvr ]; then
        test ! -e "$prefix/layer"
    else
        test -f "$prefix/layer/libedmo_openxr.so"
        echo openxr > "$data/backend"
        "$prefix/elite-layer.sh" live sh -c 'test "$EDMO_BACKEND_FILE" = "$1/backend" && test "$EDMO_XR_MODE" = live' sh "$data"
        echo openvr > "$data/backend"
        unset EDMO_XR_MODE
        "$prefix/elite-layer.sh" live sh -c 'test -z "${EDMO_XR_MODE:-}"'
    fi
    "$root/uninstall.sh" --prefix "$prefix"
    test ! -e "$dest"
    test ! -e "$prefix"
    test "$(cat "$data/display.json")" = '{}'
done
