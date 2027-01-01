#!/bin/sh
# Exercise the exact ZIP supplied by CI or the release job.
set -eu
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' 0
unzip -q "$1" -d "$tmp"
cd "$tmp/$(basename "$1" .zip)"
export EDMO_SOURCE="$tmp/EDMCModernOverlay"
mkdir "$EDMO_SOURCE"
# EDMCModernOverlay 0.9.2
curl -fsSL --retry 3 https://codeload.github.com/SweetJonnySauce/EDMCModernOverlay/tar.gz/734260adde8aea7123735a92861fb7f14303da49 -o "$tmp/edmo.tar.gz"
tar -xzf "$tmp/edmo.tar.gz" --strip-components=1 -C "$EDMO_SOURCE"
/usr/bin/python3 -m venv "$tmp/custom"
python="$tmp/custom/bin/python"
"$python" -m pip install --only-binary=:all: -r requirements.txt
cmake -S . -B build -DEDMO_BUILD_OPENVR=ON -DCMAKE_BUILD_TYPE=Release -DPython3_EXECUTABLE="$python"
cmake --build build --parallel 2
LIBGL_ALWAYS_SOFTWARE=1 xvfb-run -a ctest --test-dir build --output-on-failure
sh tests/install.sh
TEST_CUSTOM_PYTHON="$python" sh tests/install.sh openvr
