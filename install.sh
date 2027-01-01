#!/bin/sh
set -eu
usage() {
    echo 'Usage: install.sh [--backend openxr|openvr|both] [--python ABSOLUTE_PYTHON] [--prefix ABSOLUTE_DIR] [--edmc native|flatpak | --plugins ABSOLUTE_DIR]'
}
prefix=${XDG_DATA_HOME:-"$HOME/.local/share"}/ModernOverlayVR
native=${XDG_DATA_HOME:-"$HOME/.local/share"}/EDMarketConnector/plugins
flatpak=$HOME/.var/app/io.edcd.EDMarketConnector/data/EDMarketConnector/plugins
plugins=
backend=openxr
python=
while [ "$#" -gt 0 ]; do
    case $1 in
        --help|-h) usage; exit 0 ;;
        --backend|--python|--prefix|--edmc|--plugins) [ "$#" -ge 2 ] || { usage >&2; exit 2; } ;;
        *) usage >&2; exit 2 ;;
    esac
    case $1 in
        --backend) backend=$2 ;;
        --python) python=$2; [ -n "$python" ] || { usage >&2; exit 2; } ;;
        --prefix) prefix=$2 ;;
        --plugins) plugins=$2 ;;
        --edmc) case $2 in
            native) plugins=$native ;;
            flatpak) plugins=$flatpak ;;
            *) usage >&2; exit 2 ;;
        esac ;;
    esac
    shift 2
done
case $backend in
    openxr) xr=ON; vr=OFF ;;
    openvr) xr=OFF; vr=ON ;;
    both) xr=ON; vr=ON ;;
    *) usage >&2; exit 2 ;;
esac
if [ -z "$plugins" ]; then
    if [ -d "$flatpak" ] && [ -d "$native" ]; then
        echo 'Both plugin directories exist. Select --edmc native or --edmc flatpak.' >&2
        exit 2
    fi
    plugins=$native
    if [ -d "$flatpak" ]; then plugins=$flatpak; fi
fi
for dir in "$prefix" "$plugins"; do
    case $dir in /*) ;; *) echo "Expected absolute directory: $dir" >&2; exit 2 ;; esac
done
root=$(CDPATH= cd -P "$(dirname "$0")" && pwd)
dependencies() {
    echo "Host packages for $backend (run the appropriate command yourself):"
    deb="build-essential cmake nlohmann-json3-dev python3-venv libgl1 libegl1 libxkbcommon0 libglib2.0-0 libdbus-1-3 libfontconfig1 fonts-dejavu-core"
    arch="base-devel cmake nlohmann-json python libglvnd libxkbcommon glib2 dbus fontconfig ttf-dejavu"
    fed="gcc-c++ make cmake json-devel python3 python3-pip libglvnd-glx libglvnd-egl libxkbcommon glib2 dbus-libs fontconfig dejavu-sans-fonts"
    if [ "$xr" = ON ]; then
        deb="$deb libvulkan-dev"
        arch="$arch vulkan-headers vulkan-icd-loader"
        fed="$fed vulkan-headers vulkan-loader-devel"
    fi
    if [ "$vr" = ON ]; then
        deb="$deb libglfw3-dev libgl-dev"
        arch="$arch glfw"
        fed="$fed glfw-devel libglvnd-devel"
    fi
    echo "Ubuntu/Debian: sudo apt install $deb"
    echo "Arch: sudo pacman -S --needed $arch"
    echo "Fedora: sudo dnf install $fed"
}
fail() {
    echo "$*" >&2
    dependencies >&2
    exit 1
}
for tool in cmake make ldd /usr/bin/python3; do
    command -v "$tool" >/dev/null || fail "Missing command: $tool"
done
if [ -n "$python" ]; then
    case $python in /*) ;; *) echo "Expected absolute Python path: $python" >&2; exit 2 ;; esac
    [ -f "$python" ] && [ -x "$python" ] || fail "Renderer interpreter is not executable: $python"
fi
[ -f "$plugins/EDMCModernOverlay/load.py" ] ||
    { echo "Install EDMCModernOverlay 0.9.2 in $plugins or check --plugins." >&2; exit 1; }
if [ -z "$python" ]; then
    /usr/bin/python3 -I -c 'import venv, ensurepip' || fail "Missing Python venv or ensurepip support."
fi
build=$(mktemp -d)
trap 'rm -rf "$build"' 0
# CMake checks the compiler and only the selected backend's development files.
cmake -S "$root" -B "$build" -DBUILD_TESTING=OFF -DCMAKE_BUILD_TYPE=Release \
    -DEDMO_BUILD_OPENXR="$xr" -DEDMO_BUILD_OPENVR="$vr" || fail "CMake preflight failed for $backend."
cmake --build "$build" --parallel || fail "Build failed for $backend."
check_links() {
    libs=$(LC_ALL=C ldd "$1" 2>&1) || fail "Cannot inspect $1: $libs"
    case $libs in *"not found"*) fail "Missing libraries for $1: $libs" ;; esac
}
if [ "$xr" = ON ]; then check_links "$build/layer/libedmo_openxr.so"; fi
if [ "$vr" = ON ]; then check_links "$build/edmo_openvr"; fi
/usr/bin/python3 -I "$root/scripts/install.py" "$build" "$backend" "$prefix" "$plugins" "$python" ||
    fail "Installation failed. Check the errors above."
