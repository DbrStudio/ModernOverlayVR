#!/bin/sh
# EDMO_SOURCE is an unmodified EDMCModernOverlay 0.9.2 checkout.
set -eu
root=$(CDPATH= cd -P "$(dirname "$0")/.." && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' 0
: "${EDMO_SOURCE:?Set EDMO_SOURCE to EDMCModernOverlay 0.9.2}"
install_mode() {
    "$root/install.sh" --backend "$mode" --prefix "$prefix" --plugins "$plugins" "$@"
}
reject() {
    expected=$1
    shift
    if install_mode "$@" >"$tmp/error" 2>&1; then
        echo "Unexpected success: $*" >&2
        exit 1
    fi
    grep -F "$expected" "$tmp/error" || { cat "$tmp/error"; exit 1; }
    cmp "$tmp/record" "$dest/renderer-python"
    cmp "$tmp/original" "$dest/load.py"
}
for mode in ${1:-openxr openvr both}; do
    prefix="$tmp/$mode/app path"
    plugins="$tmp/$mode/EDMC/plugins"
    dest="$plugins/ModernOverlayVR"
    data="$tmp/$mode/EDMC/edmo-vr"
    mkdir -p "$data" "$plugins"
    echo '{}' > "$data/display.json"
    ln -s "$EDMO_SOURCE" "$plugins/EDMCModernOverlay"
    python="$prefix/venv/bin/python"
    if [ -n "${TEST_CUSTOM_PYTHON:-}" ]; then
        python="$TEST_CUSTOM_PYTHON"
        install_mode --python "$python"
        test ! -e "$prefix/venv"
    else
        install_mode
        touch "$prefix/venv/reuse"
        install_mode
        test -f "$prefix/venv/reuse"
    fi
    test -f "$dest/load.py"
    test "$(cat "$dest/renderer-python")" = "$python"
    "$python" -E -B "$dest/renderer/modern.py" --smoke-test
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
    if [ "$mode" = both ]; then
        cp "$dest/renderer-python" "$tmp/record"
        cp "$dest/load.py" "$tmp/original"
        if [ -z "${TEST_CUSTOM_PYTHON:-}" ]; then
            # Force an upgrade, then deny pip any source of replacement wheels.
            echo old > "$prefix/venv/.modernoverlayvr"
            PIP_NO_INDEX=1 PIP_FIND_LINKS= reject "No matching distribution"
            test -f "$prefix/venv/reuse"
            "$python" -E -B "$dest/renderer/modern.py" --smoke-test
        fi
        rm "$plugins/EDMCModernOverlay"
        reject "Install EDMCModernOverlay"
        mkdir "$plugins/EDMCModernOverlay"
        touch "$plugins/EDMCModernOverlay/load.py"
        reject "legacy_processor.py" --python "$python"
        rm "$plugins/EDMCModernOverlay/load.py"
        rmdir "$plugins/EDMCModernOverlay"
        ln -s "$EDMO_SOURCE" "$plugins/EDMCModernOverlay"
        /usr/bin/python3 -m venv --without-pip "$tmp/empty"
        reject "No module named 'PySide6'" --python "$tmp/empty/bin/python"
        mkdir "$tmp/bin"
        # Ask real CMake to simulate missing development packages.
        cmake=$(command -v cmake)
        cat > "$tmp/bin/cmake" <<'SH'
#!/bin/sh
exec "$REAL_CMAKE" "$@" "-DCMAKE_DISABLE_FIND_PACKAGE_$MISSING=TRUE"
SH
        chmod +x "$tmp/bin/cmake"
        for package in glfw3 Vulkan; do
            REAL_CMAKE="$cmake" MISSING="$package" PATH="$tmp/bin:$PATH" reject "CMake preflight failed" --python "$python"
            grep -F "CMAKE_DISABLE_FIND_PACKAGE_$package" "$tmp/error"
        done
        rm "$tmp/bin/cmake"
        printf '#!/bin/sh\necho "libmissing.so => not found"\n' > "$tmp/bin/ldd"
        chmod +x "$tmp/bin/ldd"
        PATH="$tmp/bin:$PATH" reject "libmissing.so" --python "$python"
        mv "$dest/vr_settings.py" "$tmp/settings"
        mkdir "$dest/vr_settings.py"
        reject "vr_settings.py" --python "$(dirname "$python")/./$(basename "$python")"
        rmdir "$dest/vr_settings.py"
        mv "$tmp/settings" "$dest/vr_settings.py"
    fi
    if [ -n "${TEST_CUSTOM_PYTHON:-}" ]; then
        mkdir "$prefix/venv"
        touch "$prefix/venv/user-owned"
    fi
    "$root/uninstall.sh" --prefix "$prefix"
    if [ -n "${TEST_CUSTOM_PYTHON:-}" ]; then
        test -f "$prefix/venv/user-owned"
        rm "$prefix/venv/user-owned"
        rmdir "$prefix/venv" "$prefix"
    fi
    test ! -e "$dest"
    test ! -e "$prefix"
    test "$(cat "$data/display.json")" = '{}'
    if [ -n "${TEST_CUSTOM_PYTHON:-}" ]; then test -x "$python"; fi
done
