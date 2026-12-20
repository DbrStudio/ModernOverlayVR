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
python=/usr/bin/python3
while [ "$#" -gt 0 ]; do
    case $1 in
        --help|-h) usage; exit 0 ;;
        --backend|--python|--prefix|--edmc|--plugins) [ "$#" -ge 2 ] || { usage >&2; exit 2; } ;;
        *) usage >&2; exit 2 ;;
    esac
    case $1 in
        --backend) backend=$2 ;;
        --python) python=$2 ;;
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
case $python in
    /*) ;;
    *) echo "Expected absolute Python path: $python" >&2; exit 2 ;;
esac
if [ ! -f "$python" ] || [ ! -x "$python" ]; then
    echo "Renderer interpreter is not executable: $python" >&2
    exit 2
fi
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
build=$(mktemp -d)
trap 'rm -rf "$build"' 0
cmake -S "$root" -B "$build" -DBUILD_TESTING=OFF -DCMAKE_BUILD_TYPE=Release \
    -DEDMO_BUILD_OPENXR="$xr" -DEDMO_BUILD_OPENVR="$vr"
cmake --build "$build" --parallel
mkdir -p "$prefix" "$plugins/ModernOverlayVR/renderer"
prefix=$(CDPATH= cd -P "$prefix" && pwd)
plugins=$(CDPATH= cd -P "$plugins" && pwd)
# Rename complete files so readers never see a partially copied library or script.
publish() (
    tmp=$(mktemp "$2.tmp.XXXXXX")
    trap 'rm -f "$tmp"' 0
    cp "$1" "$tmp"
    chmod "$3" "$tmp"
    mv -f "$tmp" "$2"
)
if [ "$xr" = ON ]; then
    mkdir -p "$prefix/layer"
    for file in edmo.json libedmo_openxr.so; do
        publish "$build/layer/$file" "$prefix/layer/$file" 644
    done
    publish "$root/scripts/elite-layer.sh" "$prefix/elite-layer.sh" 755
    printf 'Installed wrapper: %s/elite-layer.sh\n' "$prefix"
fi
if [ "$vr" = ON ]; then
    publish "$build/edmo_openvr" "$prefix/edmo_openvr" 755
    printf 'Installed SteamVR helper: %s/edmo_openvr\n' "$prefix"
fi
dest=$plugins/ModernOverlayVR
for file in modern.py channel.py; do publish "$root/renderer/$file" "$dest/renderer/$file" 644; done
printf '%s\n%s/edmo_openvr\n' "$backend" "$prefix" > "$build/backends"
publish "$build/backends" "$dest/backends" 644
printf '%s\n' "$python" > "$build/renderer-python"
publish "$build/renderer-python" "$dest/renderer-python" 644
for file in vr_settings.py load.py; do publish "$root/edmc/$file" "$dest/$file" 644; done
printf '%s/edmo-vr\n' "$(dirname "$plugins")" > "$build/data-path"
publish "$build/data-path" "$prefix/data-path" 644
printf '%s\n' "$plugins" > "$build/plugins-path"
publish "$build/plugins-path" "$prefix/plugins-path" 644
publish "$root/scripts/overlay-test" "$prefix/overlay-test" 755
printf 'Installed plugin: %s (%s)\n' "$dest" "$backend"
